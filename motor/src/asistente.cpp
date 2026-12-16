#include "ajedrez/asistente.hpp"

#include <cstdlib>

#include "ajedrez/generador.hpp"
#include "direcciones.hpp"

namespace ajedrez {

namespace {

ClasificacionDestino invalido(std::string motivo) {
    ClasificacionDestino r;
    r.motivo = std::move(motivo);
    return r;
}

std::string mayuscula(std::string s) {
    // Solo para la primera letra de los nombres de pieza (todos empiezan con ASCII).
    if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 'a' + 'A');
    return s;
}

// Explica por qué un intento de enroque (rey dos columnas a un lado) no es legal.
std::string motivoEnroque(const Posicion& pos, Color yo, bool corto) {
    const Color rival = opuesto(yo);
    const int fila = yo == Color::Blanco ? 0 : 7;
    const Enroque derecho = corto ? (yo == Color::Blanco ? ENROQUE_BLANCO_CORTO : ENROQUE_NEGRO_CORTO)
                                  : (yo == Color::Blanco ? ENROQUE_BLANCO_LARGO : ENROQUE_NEGRO_LARGO);
    if (!pos.puedeEnrocar(derecho)) {
        return "Ya no hay derecho a ese enroque: el rey o esa torre se movieron (o la torre fue capturada).";
    }
    if (pos.enJaque(yo)) return "No se puede enrocar estando en jaque.";
    const int entre[3] = {corto ? 5 : 3, corto ? 6 : 2, corto ? -1 : 1};  // columnas que deben estar vacías
    for (int col : entre) {
        if (col >= 0 && !pos.en(crearCasilla(col, fila)).vacia()) return "Hay piezas entre el rey y la torre.";
    }
    for (int col : {corto ? 5 : 3, corto ? 6 : 2}) {
        if (pos.atacada(crearCasilla(col, fila), rival)) {
            return "El rey pasaría por una casilla atacada (" + nombreCasilla(crearCasilla(col, fila)) + ").";
        }
    }
    return "Enroque no permitido.";
}

// ¿Están desde y hasta en la misma recta (torre) o diagonal (alfil)?
bool mismaRecta(Casilla a, Casilla b) { return columnaDe(a) == columnaDe(b) || filaDe(a) == filaDe(b); }
bool mismaDiagonal(Casilla a, Casilla b) {
    return std::abs(columnaDe(a) - columnaDe(b)) == std::abs(filaDe(a) - filaDe(b));
}

// Motivo cuando la pieza simplemente no puede llegar allí (geometría o camino bloqueado).
std::string motivoGeometrico(Pieza p, Casilla desde, Casilla hasta) {
    const std::string nombre = mayuscula(nombrePieza(p.tipo));
    const std::string ruta = " de " + nombreCasilla(desde) + " a " + nombreCasilla(hasta);
    switch (p.tipo) {
        case TipoPieza::Peon: {
            const int avance = p.color == Color::Blanco ? +1 : -1;
            const int df = (filaDe(hasta) - filaDe(desde)) * avance;  // positivo = hacia adelante
            const int dc = std::abs(columnaDe(hasta) - columnaDe(desde));
            if (dc == 0 && (df == 1 || df == 2)) {
                if (df == 2 && filaDe(desde) != (p.color == Color::Blanco ? 1 : 6)) {
                    return "El peón solo avanza dos casillas desde su posición inicial.";
                }
                return "El peón no puede avanzar: el camino está ocupado (el peón no captura de frente).";
            }
            if (dc == 1 && df == 1) return "El peón solo se mueve en diagonal para capturar.";
            return "El peón no se mueve así" + ruta + ".";
        }
        case TipoPieza::Alfil:
            if (mismaDiagonal(desde, hasta)) return "Hay una pieza bloqueando el camino del alfil.";
            return "El alfil solo se mueve en diagonal.";
        case TipoPieza::Torre:
            if (mismaRecta(desde, hasta)) return "Hay una pieza bloqueando el camino de la torre.";
            return "La torre solo se mueve en línea recta (fila o columna).";
        case TipoPieza::Dama:
            if (mismaRecta(desde, hasta) || mismaDiagonal(desde, hasta)) {
                return "Hay una pieza bloqueando el camino de la dama.";
            }
            return "La dama se mueve en línea recta o en diagonal.";
        case TipoPieza::Caballo: return "El caballo se mueve en forma de L.";
        case TipoPieza::Rey: return "El rey solo se mueve una casilla (salvo al enrocar).";
        case TipoPieza::Ninguna: break;
    }
    return nombre + " no puede ir" + ruta + ".";
}

}  // namespace

ClasificacionDestino clasificarDestino(const Posicion& pos, Casilla desde, Casilla hasta) {
    if (desde < 0 || desde > 63 || hasta < 0 || hasta > 63) return invalido("Casilla fuera del tablero.");
    const Pieza p = pos.en(desde);
    if (p.vacia()) return invalido("No hay ninguna pieza en " + nombreCasilla(desde) + ".");
    if (p.color != pos.turno()) {
        return invalido(std::string("Es el turno de las ") + nombreColor(pos.turno()) + ".");
    }
    if (desde == hasta) return invalido("La pieza debe moverse a otra casilla.");

    // ¿Es legal? (Para una promoción hay 4 movimientos legales con el mismo destino; basta uno.)
    for (const Movimiento& m : generarLegales(pos)) {
        if (m.desde != desde || m.hasta != hasta) continue;
        ClasificacionDestino r;
        r.tipo = m.captura ? TipoDestino::Captura : TipoDestino::Movimiento;
        if (m.enroque) {
            r.especial = columnaDe(m.hasta) == 6 ? JugadaEspecial::EnroqueCorto : JugadaEspecial::EnroqueLargo;
        } else if (m.alPaso) {
            r.especial = JugadaEspecial::AlPaso;
        } else if (m.esPromocion()) {
            r.especial = JugadaEspecial::Promocion;
        }
        return r;
    }

    // No es legal: buscar la explicación más útil para el usuario.
    const Pieza destino = pos.en(hasta);
    if (!destino.vacia() && destino.color == p.color) {
        return invalido("La casilla " + nombreCasilla(hasta) + " está ocupada por una pieza propia.");
    }

    // ¿La pieza "sabe" llegar allí, pero la jugada deja al propio rey en jaque?
    for (const Movimiento& m : generarPseudoLegales(pos)) {
        if (m.desde != desde || m.hasta != hasta) continue;
        if (p.tipo == TipoPieza::Rey) {
            return invalido("El rey no puede ir a " + nombreCasilla(hasta) + ": quedaría en jaque.");
        }
        if (pos.enJaque()) return invalido("Tu rey está en jaque y esta jugada no lo resuelve.");
        return invalido("Esa pieza está clavada: moverla dejaría a tu rey en jaque.");
    }

    // ¿Intento de enroque?
    const Casilla casillaRey = crearCasilla(4, p.color == Color::Blanco ? 0 : 7);
    if (p.tipo == TipoPieza::Rey && desde == casillaRey && filaDe(hasta) == filaDe(desde) &&
        std::abs(columnaDe(hasta) - columnaDe(desde)) == 2) {
        return invalido(motivoEnroque(pos, p.color, columnaDe(hasta) == 6));
    }

    return invalido(motivoGeometrico(p, desde, hasta));
}

namespace {

// Casillas del patrón de movimiento de la pieza en "desde" (sin mirar si la jugada es legal):
//   - caballo y rey: todos sus saltos dentro del tablero (y las casillas de enroque si el rey
//     está en su casilla inicial y conserva el derecho);
//   - alfil, torre y dama: cada rayo hasta la primera pieza, incluida;
//   - peón: el avance (y el doble avance desde su fila inicial si la primera casilla está
//     libre) y las diagonales donde hay una pieza o se puede capturar al paso.
std::vector<Casilla> patronDeMovimiento(const Posicion& pos, Casilla desde) {
    using namespace direcciones;
    std::vector<Casilla> r;
    const Pieza p = pos.en(desde);
    auto saltos = [&](const int (&dirs)[8][2]) {
        for (const auto& d : dirs) {
            const Casilla s = desplazar(desde, d[0], d[1]);
            if (s != SIN_CASILLA) r.push_back(s);
        }
    };
    auto rayos = [&](const int (&dirs)[4][2]) {
        for (const auto& d : dirs) {
            for (Casilla s = desplazar(desde, d[0], d[1]); s != SIN_CASILLA; s = desplazar(s, d[0], d[1])) {
                r.push_back(s);
                if (!pos.en(s).vacia()) break;
            }
        }
    };
    switch (p.tipo) {
        case TipoPieza::Peon: {
            const int avance = p.color == Color::Blanco ? +1 : -1;
            const int filaInicial = p.color == Color::Blanco ? 1 : 6;
            const Casilla una = desplazar(desde, 0, avance);
            if (una != SIN_CASILLA) {
                r.push_back(una);
                if (filaDe(desde) == filaInicial && pos.en(una).vacia()) r.push_back(desplazar(desde, 0, 2 * avance));
            }
            for (int dc : {-1, +1}) {
                const Casilla d = desplazar(desde, dc, avance);
                if (d != SIN_CASILLA && (!pos.en(d).vacia() || d == pos.alPaso())) r.push_back(d);
            }
            break;
        }
        case TipoPieza::Caballo: saltos(SALTOS_CABALLO); break;
        case TipoPieza::Rey: {
            saltos(PASOS_REY);
            const int fila = p.color == Color::Blanco ? 0 : 7;
            const bool blanco = p.color == Color::Blanco;
            if (desde == crearCasilla(4, fila)) {
                if (pos.puedeEnrocar(blanco ? ENROQUE_BLANCO_CORTO : ENROQUE_NEGRO_CORTO)) r.push_back(crearCasilla(6, fila));
                if (pos.puedeEnrocar(blanco ? ENROQUE_BLANCO_LARGO : ENROQUE_NEGRO_LARGO)) r.push_back(crearCasilla(2, fila));
            }
            break;
        }
        case TipoPieza::Alfil: rayos(DIAGONALES); break;
        case TipoPieza::Torre: rayos(RECTAS); break;
        case TipoPieza::Dama:
            rayos(DIAGONALES);
            rayos(RECTAS);
            break;
        case TipoPieza::Ninguna: break;
    }
    return r;
}

}  // namespace

std::vector<DestinoMarcado> destinosParaMarcar(const Posicion& pos, Casilla desde) {
    std::vector<DestinoMarcado> r;
    if (desde < 0 || desde > 63) return r;
    const Pieza p = pos.en(desde);
    if (p.vacia() || p.color != pos.turno()) return r;

    std::array<bool, 64> incluir{};
    for (Casilla c : patronDeMovimiento(pos, desde)) incluir[static_cast<std::size_t>(c)] = true;
    for (const Movimiento& m : generarLegales(pos)) {  // por seguridad: toda jugada legal se marca
        if (m.desde == desde) incluir[static_cast<std::size_t>(m.hasta)] = true;
    }
    for (Casilla c = 0; c < 64; ++c) {
        if (incluir[static_cast<std::size_t>(c)]) r.push_back({c, clasificarDestino(pos, desde, c)});
    }
    return r;
}

std::array<ClasificacionDestino, 64> clasificarDestinos(const Posicion& pos, Casilla desde) {
    std::array<ClasificacionDestino, 64> r;
    for (Casilla c = 0; c < 64; ++c) r[static_cast<std::size_t>(c)] = clasificarDestino(pos, desde, c);
    return r;
}

}  // namespace ajedrez
