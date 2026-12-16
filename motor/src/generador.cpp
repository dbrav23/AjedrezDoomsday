#include "ajedrez/generador.hpp"

#include "direcciones.hpp"

namespace ajedrez {

using namespace direcciones;

namespace {

using Lista = std::vector<Movimiento>;

// Agrega un movimiento de peón; si llega a la última fila lo agrega 4 veces, una por cada
// pieza de promoción posible (el enunciado exige que quien juega elija).
void agregarDePeon(Lista& lista, Movimiento m, bool corona) {
    if (!corona) {
        lista.push_back(m);
        return;
    }
    for (TipoPieza t : {TipoPieza::Dama, TipoPieza::Torre, TipoPieza::Alfil, TipoPieza::Caballo}) {
        m.promocion = t;
        lista.push_back(m);
    }
}

void generarPeon(const Posicion& pos, Casilla c, Color yo, Lista& lista) {
    const int avance = yo == Color::Blanco ? +1 : -1;  // los peones blancos suben de fila
    const int filaInicial = yo == Color::Blanco ? 1 : 6;
    const int filaFinal = yo == Color::Blanco ? 7 : 0;

    // Avance de una casilla (y de dos desde la fila inicial), solo a casillas vacías.
    const Casilla una = desplazar(c, 0, avance);
    if (una != SIN_CASILLA && pos.en(una).vacia()) {
        agregarDePeon(lista, Movimiento{c, una}, filaDe(una) == filaFinal);
        if (filaDe(c) == filaInicial) {
            const Casilla dos = desplazar(c, 0, 2 * avance);
            if (pos.en(dos).vacia()) {
                Movimiento m{c, dos};
                m.doblePaso = true;
                lista.push_back(m);
            }
        }
    }

    // Capturas en diagonal hacia adelante, incluida la captura al paso.
    for (int dc : {-1, +1}) {
        const Casilla d = desplazar(c, dc, avance);
        if (d == SIN_CASILLA) continue;
        const Pieza objetivo = pos.en(d);
        Movimiento m{c, d};
        if (!objetivo.vacia() && objetivo.color != yo) {
            m.captura = true;
            agregarDePeon(lista, m, filaDe(d) == filaFinal);
        } else if (d == pos.alPaso()) {
            m.captura = true;
            m.alPaso = true;
            lista.push_back(m);
        }
    }
}

// Caballo y rey: un solo salto por dirección.
template <std::size_t N>
void generarSaltos(const Posicion& pos, Casilla c, Color yo, const int (&saltos)[N][2], Lista& lista) {
    for (const auto& d : saltos) {
        const Casilla s = desplazar(c, d[0], d[1]);
        if (s == SIN_CASILLA) continue;
        const Pieza objetivo = pos.en(s);
        if (!objetivo.vacia() && objetivo.color == yo) continue;  // no se captura lo propio
        Movimiento m{c, s};
        m.captura = !objetivo.vacia();
        lista.push_back(m);
    }
}

// Alfil, torre y dama: avanzan por cada dirección hasta chocar.
void generarRayos(const Posicion& pos, Casilla c, Color yo, const int (&dirs)[4][2], Lista& lista) {
    for (const auto& d : dirs) {
        for (Casilla s = desplazar(c, d[0], d[1]); s != SIN_CASILLA; s = desplazar(s, d[0], d[1])) {
            const Pieza objetivo = pos.en(s);
            if (objetivo.vacia()) {
                lista.push_back(Movimiento{c, s});
                continue;
            }
            if (objetivo.color != yo) {
                Movimiento m{c, s};
                m.captura = true;
                lista.push_back(m);
            }
            break;  // la primera pieza encontrada corta el rayo
        }
    }
}

// Enroques. Condiciones (FIDE art. 3.8.2): conservar el derecho (ni rey ni torre se han
// movido), casillas entre rey y torre vacías, el rey no está en jaque y no pasa ni cae en
// una casilla atacada.
void generarEnroques(const Posicion& pos, Color yo, Lista& lista) {
    const Color rival = opuesto(yo);
    if (pos.enJaque(yo)) return;

    const int fila = yo == Color::Blanco ? 0 : 7;
    const Casilla e = crearCasilla(4, fila);
    const Enroque corto = yo == Color::Blanco ? ENROQUE_BLANCO_CORTO : ENROQUE_NEGRO_CORTO;
    const Enroque largo = yo == Color::Blanco ? ENROQUE_BLANCO_LARGO : ENROQUE_NEGRO_LARGO;

    if (pos.puedeEnrocar(corto)) {
        const Casilla f = crearCasilla(5, fila), g = crearCasilla(6, fila);
        if (pos.en(f).vacia() && pos.en(g).vacia() && !pos.atacada(f, rival) && !pos.atacada(g, rival)) {
            Movimiento m{e, g};
            m.enroque = true;
            lista.push_back(m);
        }
    }
    if (pos.puedeEnrocar(largo)) {
        const Casilla d = crearCasilla(3, fila), c = crearCasilla(2, fila), b = crearCasilla(1, fila);
        // b debe estar vacía (pasa la torre) pero puede estar atacada (el rey no pasa por b).
        if (pos.en(d).vacia() && pos.en(c).vacia() && pos.en(b).vacia() && !pos.atacada(d, rival) &&
            !pos.atacada(c, rival)) {
            Movimiento m{e, c};
            m.enroque = true;
            lista.push_back(m);
        }
    }
}

}  // namespace

std::vector<Movimiento> generarPseudoLegales(const Posicion& pos) {
    Lista lista;
    lista.reserve(64);
    const Color yo = pos.turno();
    for (Casilla c = 0; c < 64; ++c) {
        const Pieza p = pos.en(c);
        if (p.vacia() || p.color != yo) continue;
        switch (p.tipo) {
            case TipoPieza::Peon: generarPeon(pos, c, yo, lista); break;
            case TipoPieza::Caballo: generarSaltos(pos, c, yo, SALTOS_CABALLO, lista); break;
            case TipoPieza::Alfil: generarRayos(pos, c, yo, DIAGONALES, lista); break;
            case TipoPieza::Torre: generarRayos(pos, c, yo, RECTAS, lista); break;
            case TipoPieza::Dama:
                generarRayos(pos, c, yo, DIAGONALES, lista);
                generarRayos(pos, c, yo, RECTAS, lista);
                break;
            case TipoPieza::Rey: generarSaltos(pos, c, yo, PASOS_REY, lista); break;
            case TipoPieza::Ninguna: break;
        }
    }
    generarEnroques(pos, yo, lista);
    return lista;
}

std::vector<Movimiento> generarLegales(const Posicion& pos) {
    const Color yo = pos.turno();
    Lista legales;
    for (const Movimiento& m : generarPseudoLegales(pos)) {
        // Se juega la jugada "en borrador" y se descarta si el propio rey queda atacado.
        if (!pos.aplicar(m).enJaque(yo)) legales.push_back(m);
    }
    return legales;
}

std::optional<Movimiento> buscarLegal(const Posicion& pos, Casilla desde, Casilla hasta,
                                      TipoPieza promocion) {
    for (const Movimiento& m : generarLegales(pos)) {
        if (m.desde == desde && m.hasta == hasta && m.promocion == promocion) return m;
    }
    return std::nullopt;
}

bool hayAlPasoLegal(const Posicion& pos) {
    if (pos.alPaso() == SIN_CASILLA) return false;
    for (const Movimiento& m : generarLegales(pos)) {
        if (m.alPaso) return true;
    }
    return false;
}

std::uint64_t perft(const Posicion& pos, int profundidad) {
    if (profundidad <= 0) return 1;
    const std::vector<Movimiento> movs = generarLegales(pos);
    if (profundidad == 1) return movs.size();
    std::uint64_t total = 0;
    for (const Movimiento& m : movs) total += perft(pos.aplicar(m), profundidad - 1);
    return total;
}

}  // namespace ajedrez
