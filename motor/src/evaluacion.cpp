#include "ajedrez/evaluacion.hpp"

#include <algorithm>
#include <cstdlib>
#include <vector>

#include "ajedrez/generador.hpp"

namespace ajedrez {

namespace {

// --- Pesos (centipeones). Valores iniciales razonables [supuesto]; se ajustarán con
// partidas motor contra motor y quedarán registrados en la bitácora. ---
constexpr int PESO_ESCUDO_CERCA = 12;   // peón propio justo delante del rey
constexpr int PESO_ESCUDO_LEJOS = 6;    // peón propio dos filas delante del rey
constexpr int PESO_ZONA_ATACADA = 8;    // por cada casilla alrededor del rey atacada por el rival
constexpr int PESO_MOVILIDAD = 4;       // por cada jugada disponible de diferencia
constexpr int PESO_CENTRO = 6;          // d4, e4, d5, e5
constexpr int PESO_CENTRO_AMPLIO = 2;   // resto del cuadrado c3-f6
constexpr int PESO_CAMPO_RIVAL = 1;     // casillas de la mitad del rival
// La seguridad del rey solo importa si el rival aún puede atacar: tiene dama o al menos
// esta cantidad de material en piezas (sin contar peones).
constexpr int MATERIAL_PIEZAS_PARA_ATAQUE = 1300;

int signo(Color c, Color punto) { return c == punto ? 1 : -1; }

// ---------------------------------------------------------------------------------------
// Amenazas
//
// "Ganancia" de una amenaza sobre una pieza: lo que el rival ganaría al capturarla.
//   - Si la pieza no tiene defensa, gana su valor completo.
//   - Si tiene defensa pero el atacante más barato vale menos, gana la diferencia
//     (ej.: peón ataca a un caballo defendido: 320 - 100 = 220).
//   - En otro caso, 0 (el cambio no conviene al atacante).
std::vector<int> gananciasContra(const Posicion& pos, Color victima) {
    const Color atacante = opuesto(victima);
    std::vector<int> ganancias;
    for (Casilla c = 0; c < 64; ++c) {
        const Pieza p = pos.en(c);
        if (p.vacia() || p.color != victima || p.tipo == TipoPieza::Rey) continue;
        const TipoPieza menor = pos.atacanteMenor(c, atacante);
        if (menor == TipoPieza::Ninguna) continue;
        const bool defendida = pos.atacada(c, victima);
        int ganancia = 0;
        if (!defendida) {
            ganancia = valorPieza(p.tipo);
        } else if (menor != TipoPieza::Rey && valorPieza(menor) < valorPieza(p.tipo)) {
            ganancia = valorPieza(p.tipo) - valorPieza(menor);
        }
        if (ganancia > 0) ganancias.push_back(ganancia);
    }
    std::sort(ganancias.rbegin(), ganancias.rend());  // de mayor a menor
    return ganancias;
}

// Le toca mover a "yo". Tiene dos opciones razonables:
//   a) ejecutar su mejor amenaza (gana misAmenazas[0]) y aceptar que el rival ejecute la
//      suya (pierde susAmenazas[0]);
//   b) salvar su pieza más amenazada, pero si el rival amenaza dos (horquilla) pierde la
//      segunda (susAmenazas[1]).
// Se toma la mejor opción y se cuenta a la mitad, porque la búsqueda no la verificó.
int terminoAmenazas(const Posicion& pos) {
    const Color yo = pos.turno();
    const std::vector<int> mias = gananciasContra(pos, opuesto(yo));
    const std::vector<int> suyas = gananciasContra(pos, yo);
    auto en = [](const std::vector<int>& v, std::size_t i) { return i < v.size() ? v[i] : 0; };
    const int capturar = en(mias, 0) - en(suyas, 0);
    const int defender = -en(suyas, 1);
    return std::max(capturar, defender) / 2;
}

// ---------------------------------------------------------------------------------------
// Seguridad del rey (para un bando): escudo de peones delante del rey y casillas alrededor
// del rey atacadas por el rival.
bool rivalPuedeAtacar(const Posicion& pos, Color rival) {
    int materialPiezas = 0;
    for (Casilla c = 0; c < 64; ++c) {
        const Pieza p = pos.en(c);
        if (p.vacia() || p.color != rival) continue;
        if (p.tipo == TipoPieza::Dama) return true;
        if (p.tipo != TipoPieza::Peon && p.tipo != TipoPieza::Rey) materialPiezas += valorPieza(p.tipo);
    }
    return materialPiezas >= MATERIAL_PIEZAS_PARA_ATAQUE;
}

int seguridadDe(const Posicion& pos, Color yo) {
    const Color rival = opuesto(yo);
    if (!rivalPuedeAtacar(pos, rival)) return 0;  // en el final el rey debe ser activo
    const Casilla rey = pos.rey(yo);
    if (rey == SIN_CASILLA) return 0;
    const int adelante = yo == Color::Blanco ? +1 : -1;
    int puntos = 0;
    for (int dc = -1; dc <= 1; ++dc) {
        const Casilla cerca = desplazar(rey, dc, adelante);
        const Casilla lejos = desplazar(rey, dc, 2 * adelante);
        if (cerca != SIN_CASILLA && pos.en(cerca).es(yo, TipoPieza::Peon)) puntos += PESO_ESCUDO_CERCA;
        else if (lejos != SIN_CASILLA && pos.en(lejos).es(yo, TipoPieza::Peon)) puntos += PESO_ESCUDO_LEJOS;
    }
    for (int dc = -1; dc <= 1; ++dc) {
        for (int df = -1; df <= 1; ++df) {
            const Casilla s = desplazar(rey, dc, df);
            if (s != SIN_CASILLA && pos.atacada(s, rival)) puntos -= PESO_ZONA_ATACADA;
        }
    }
    return puntos;
}

// ---------------------------------------------------------------------------------------
// Movilidad: cuántas jugadas (pseudo-legales) tiene cada bando. Para contar las del bando
// que no está en turno se usa una copia con el turno cambiado.
int jugadasDisponibles(const Posicion& pos, Color bando) {
    if (pos.turno() == bando) return static_cast<int>(generarPseudoLegales(pos).size());
    Posicion copia = pos;
    copia.fijarTurno(bando);
    copia.fijarAlPaso(SIN_CASILLA);
    return static_cast<int>(generarPseudoLegales(copia).size());
}

// ---------------------------------------------------------------------------------------
// Control del tablero: casillas atacadas, con más peso en el centro y en el campo rival.
int pesoCasilla(Casilla c, Color yo) {
    const int col = columnaDe(c), fil = filaDe(c);
    int peso = 0;
    if ((col == 3 || col == 4) && (fil == 3 || fil == 4)) peso += PESO_CENTRO;
    else if (col >= 2 && col <= 5 && fil >= 2 && fil <= 5) peso += PESO_CENTRO_AMPLIO;
    const bool campoRival = yo == Color::Blanco ? fil >= 4 : fil <= 3;
    if (campoRival) peso += PESO_CAMPO_RIVAL;
    return peso;
}

int terminoControl(const Posicion& pos) {
    const Color yo = pos.turno(), rival = opuesto(yo);
    int puntos = 0;
    for (Casilla c = 0; c < 64; ++c) {
        if (pos.atacada(c, yo)) puntos += pesoCasilla(c, yo);
        if (pos.atacada(c, rival)) puntos -= pesoCasilla(c, rival);
    }
    return puntos;
}

}  // namespace

// =======================================================================================

const char* nombreNivel(Nivel n) {
    switch (n) {
        case Nivel::Basico: return "Básico";
        case Nivel::Medio: return "Medio";
        case Nivel::Avanzado: return "Avanzado";
    }
    return "?";
}

Criterios criteriosDeNivel(Nivel n) {
    Criterios c;
    if (n == Nivel::Medio || n == Nivel::Avanzado) c.amenazas = true;
    if (n == Nivel::Avanzado) c.seguridadRey = c.movilidad = c.control = true;
    return c;
}

std::string DesgloseEvaluacion::aTexto() const {
    std::string texto;
    auto agregar = [&texto](const char* nombre, int valor) {
        if (valor == 0) return;
        if (!texto.empty()) texto += ", ";
        texto += nombre;
        texto += valor > 0 ? " +" : " ";
        texto += std::to_string(valor);
    };
    agregar("material", material);
    agregar("amenazas", amenazas);
    agregar("rey", seguridadRey);
    agregar("movilidad", movilidad);
    agregar("control", control);
    return texto.empty() ? "material 0" : texto;
}

int valorPieza(TipoPieza t) {
    switch (t) {
        case TipoPieza::Peon: return 100;
        case TipoPieza::Caballo: return 320;
        case TipoPieza::Alfil: return 330;
        case TipoPieza::Torre: return 500;
        case TipoPieza::Dama: return 900;
        case TipoPieza::Rey:
        case TipoPieza::Ninguna: break;
    }
    return 0;
}

int materialBlancasMenosNegras(const Posicion& pos) {
    int total = 0;
    for (Casilla c = 0; c < 64; ++c) {
        const Pieza p = pos.en(c);
        if (!p.vacia()) total += signo(p.color, Color::Blanco) * valorPieza(p.tipo);
    }
    return total;
}

DesgloseEvaluacion evaluar(const Posicion& pos, const Criterios& criterios) {
    const Color yo = pos.turno();
    DesgloseEvaluacion d;
    d.material = signo(Color::Blanco, yo) * materialBlancasMenosNegras(pos);
    if (criterios.amenazas) d.amenazas = terminoAmenazas(pos);
    if (criterios.seguridadRey) d.seguridadRey = seguridadDe(pos, yo) - seguridadDe(pos, opuesto(yo));
    if (criterios.movilidad) {
        d.movilidad = PESO_MOVILIDAD * (jugadasDisponibles(pos, yo) - jugadasDisponibles(pos, opuesto(yo)));
    }
    if (criterios.control) d.control = terminoControl(pos);
    return d;
}

}  // namespace ajedrez
