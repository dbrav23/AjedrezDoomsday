#include "ajedrez/posicion.hpp"

#include <cctype>
#include <sstream>
#include <vector>

#include "direcciones.hpp"

namespace ajedrez {

using namespace direcciones;

namespace {

// Derechos de enroque que se pierden cuando una pieza sale de (o llega a) una casilla.
// Si el rey sale de e1, las blancas pierden ambos enroques; si algo sale de h1 o llega a h1
// (la torre se movió o fue capturada), pierden el corto. Igual para las demás esquinas.
std::uint8_t enroquesQueSePierden(Casilla c) {
    switch (c) {
        case 4: return ENROQUE_BLANCO_CORTO | ENROQUE_BLANCO_LARGO;   // e1
        case 7: return ENROQUE_BLANCO_CORTO;                          // h1
        case 0: return ENROQUE_BLANCO_LARGO;                          // a1
        case 60: return ENROQUE_NEGRO_CORTO | ENROQUE_NEGRO_LARGO;    // e8
        case 63: return ENROQUE_NEGRO_CORTO;                          // h8
        case 56: return ENROQUE_NEGRO_LARGO;                          // a8
        default: return ENROQUE_NINGUNO;
    }
}

bool leerEntero(const std::string& texto, int& valor) {
    if (texto.empty()) return false;
    for (char ch : texto) {
        if (!std::isdigit(static_cast<unsigned char>(ch))) return false;
    }
    try {
        valor = std::stoi(texto);
    } catch (...) {
        return false;
    }
    return true;
}

LecturaFen error(std::string mensaje) {
    LecturaFen r;
    r.error = std::move(mensaje);
    return r;
}

}  // namespace

// ---------------------------------------------------------------------------------------

Posicion Posicion::inicial() {
    // La posición inicial siempre es válida; si no lo fuera sería un error de programación.
    return *desdeFen(FEN_INICIAL).posicion;
}

LecturaFen Posicion::desdeFen(std::string_view fen) {
    std::istringstream entrada{std::string(fen)};
    std::vector<std::string> campos;
    for (std::string campo; entrada >> campo;) campos.push_back(campo);
    // Se aceptan 4 campos (sin contadores) por comodidad al escribir posiciones a mano.
    if (campos.size() != 4 && campos.size() != 6) {
        return error("El FEN debe tener 4 o 6 campos separados por espacios.");
    }

    Posicion p;

    // 1) Piezas, de la fila 8 a la 1 y de la columna a a la h.
    int fila = 7;
    int columna = 0;
    for (char ch : campos[0]) {
        if (ch == '/') {
            if (columna != 8) return error("Cada fila del FEN debe sumar 8 casillas.");
            --fila;
            columna = 0;
            if (fila < 0) return error("El FEN tiene más de 8 filas.");
        } else if (ch >= '1' && ch <= '8') {
            columna += ch - '0';
            if (columna > 8) return error("Una fila del FEN tiene más de 8 casillas.");
        } else {
            Pieza pieza;
            pieza.color = std::isupper(static_cast<unsigned char>(ch)) ? Color::Blanco : Color::Negro;
            switch (std::tolower(static_cast<unsigned char>(ch))) {
                case 'p': pieza.tipo = TipoPieza::Peon; break;
                case 'n': pieza.tipo = TipoPieza::Caballo; break;
                case 'b': pieza.tipo = TipoPieza::Alfil; break;
                case 'r': pieza.tipo = TipoPieza::Torre; break;
                case 'q': pieza.tipo = TipoPieza::Dama; break;
                case 'k': pieza.tipo = TipoPieza::Rey; break;
                default: return error(std::string("Letra de pieza desconocida en el FEN: ") + ch);
            }
            if (columna >= 8) return error("Una fila del FEN tiene más de 8 casillas.");
            p.colocar(crearCasilla(columna, fila), pieza);
            ++columna;
        }
    }
    if (fila != 0 || columna != 8) return error("El FEN debe describir exactamente 8 filas de 8 casillas.");

    // 2) Turno.
    if (campos[1] == "w") {
        p.turno_ = Color::Blanco;
    } else if (campos[1] == "b") {
        p.turno_ = Color::Negro;
    } else {
        return error("El turno debe ser 'w' (blancas) o 'b' (negras).");
    }

    // 3) Enroques.
    if (campos[2] != "-") {
        for (char ch : campos[2]) {
            std::uint8_t bit = ENROQUE_NINGUNO;
            switch (ch) {
                case 'K': bit = ENROQUE_BLANCO_CORTO; break;
                case 'Q': bit = ENROQUE_BLANCO_LARGO; break;
                case 'k': bit = ENROQUE_NEGRO_CORTO; break;
                case 'q': bit = ENROQUE_NEGRO_LARGO; break;
                default: return error(std::string("Derecho de enroque desconocido: ") + ch);
            }
            if (p.enroques_ & bit) return error("Derecho de enroque repetido en el FEN.");
            p.enroques_ |= bit;
        }
    }

    // 4) Al paso.
    if (campos[3] != "-") {
        p.alPaso_ = leerCasilla(campos[3]);
        if (p.alPaso_ == SIN_CASILLA) return error("Casilla de al paso inválida: " + campos[3]);
    }

    // 5) Contadores (opcionales).
    if (campos.size() == 6) {
        if (!leerEntero(campos[4], p.regla50_)) return error("Contador de semijugadas inválido.");
        if (!leerEntero(campos[5], p.numeroJugada_) || p.numeroJugada_ < 1) {
            return error("Número de jugada inválido.");
        }
    }

    // --- Verificaciones de que la posición es jugable ---
    int reyes[2] = {0, 0};
    for (Casilla c = 0; c < 64; ++c) {
        const Pieza pieza = p.en(c);
        if (pieza.tipo == TipoPieza::Rey) ++reyes[static_cast<int>(pieza.color)];
        if (pieza.tipo == TipoPieza::Peon && (filaDe(c) == 0 || filaDe(c) == 7)) {
            return error("Hay un peón en la primera u octava fila (" + nombreCasilla(c) + ").");
        }
    }
    if (reyes[0] != 1 || reyes[1] != 1) return error("Cada bando debe tener exactamente un rey.");

    // El enroque solo es posible si el rey y la torre siguen en sus casillas iniciales.
    const Pieza reyB{TipoPieza::Rey, Color::Blanco}, torreB{TipoPieza::Torre, Color::Blanco};
    const Pieza reyN{TipoPieza::Rey, Color::Negro}, torreN{TipoPieza::Torre, Color::Negro};
    if (p.puedeEnrocar(ENROQUE_BLANCO_CORTO) && !(p.en(4) == reyB && p.en(7) == torreB))
        return error("Enroque corto blanco imposible: el rey debe estar en e1 y la torre en h1.");
    if (p.puedeEnrocar(ENROQUE_BLANCO_LARGO) && !(p.en(4) == reyB && p.en(0) == torreB))
        return error("Enroque largo blanco imposible: el rey debe estar en e1 y la torre en a1.");
    if (p.puedeEnrocar(ENROQUE_NEGRO_CORTO) && !(p.en(60) == reyN && p.en(63) == torreN))
        return error("Enroque corto negro imposible: el rey debe estar en e8 y la torre en h8.");
    if (p.puedeEnrocar(ENROQUE_NEGRO_LARGO) && !(p.en(60) == reyN && p.en(56) == torreN))
        return error("Enroque largo negro imposible: el rey debe estar en e8 y la torre en a8.");

    // Al paso: debe corresponder a un doble paso del bando que acaba de mover.
    // Si juegan blancas, las negras acaban de mover de la fila 7 a la 5 y la casilla saltada
    // está en la fila 6 (índice 5). Al revés si juegan negras.
    if (p.alPaso_ != SIN_CASILLA) {
        const bool juegaBlanco = p.turno_ == Color::Blanco;
        const int filaEsperada = juegaBlanco ? 5 : 2;
        const int haciaElPeon = juegaBlanco ? -1 : +1;  // de la casilla saltada al peón
        const Color quienMovio = opuesto(p.turno_);
        const Casilla peon = desplazar(p.alPaso_, 0, haciaElPeon);
        const Casilla origen = desplazar(p.alPaso_, 0, -haciaElPeon);
        if (filaDe(p.alPaso_) != filaEsperada || !p.en(p.alPaso_).vacia() ||
            !p.en(origen).vacia() || !p.en(peon).es(quienMovio, TipoPieza::Peon)) {
            return error("La casilla de al paso " + campos[3] +
                         " no corresponde a un doble paso del bando que acaba de mover.");
        }
    }

    // El bando que NO está en turno no puede estar en jaque (su rey sería capturable).
    if (p.enJaque(opuesto(p.turno_))) {
        return error(std::string("Posición imposible: las ") + nombreColor(opuesto(p.turno_)) +
                     " están en jaque pero no les toca jugar.");
    }

    LecturaFen r;
    r.posicion = p;
    return r;
}

std::string Posicion::aFen() const {
    std::string fen;
    for (int fila = 7; fila >= 0; --fila) {
        int vacias = 0;
        for (int col = 0; col < 8; ++col) {
            const Pieza p = en(crearCasilla(col, fila));
            if (p.vacia()) {
                ++vacias;
                continue;
            }
            if (vacias > 0) fen += static_cast<char>('0' + vacias);
            vacias = 0;
            fen += letraFen(p);
        }
        if (vacias > 0) fen += static_cast<char>('0' + vacias);
        if (fila > 0) fen += '/';
    }
    fen += turno_ == Color::Blanco ? " w " : " b ";
    if (enroques_ == ENROQUE_NINGUNO) {
        fen += '-';
    } else {
        if (puedeEnrocar(ENROQUE_BLANCO_CORTO)) fen += 'K';
        if (puedeEnrocar(ENROQUE_BLANCO_LARGO)) fen += 'Q';
        if (puedeEnrocar(ENROQUE_NEGRO_CORTO)) fen += 'k';
        if (puedeEnrocar(ENROQUE_NEGRO_LARGO)) fen += 'q';
    }
    fen += ' ';
    fen += alPaso_ == SIN_CASILLA ? "-" : nombreCasilla(alPaso_);
    fen += ' ' + std::to_string(regla50_) + ' ' + std::to_string(numeroJugada_);
    return fen;
}

// ---------------------------------------------------------------------------------------

Casilla Posicion::rey(Color c) const {
    for (Casilla s = 0; s < 64; ++s) {
        if (en(s).es(c, TipoPieza::Rey)) return s;
    }
    return SIN_CASILLA;
}

bool Posicion::atacada(Casilla c, Color atacante) const {
    // Se mira "hacia afuera" desde la casilla c: si desde c, moviéndose como un caballo,
    // se llega a un caballo atacante, ese caballo ataca c. Lo mismo para cada tipo.

    // Peones: un peón blanco en (col±1, fila-1) ataca c; uno negro en (col±1, fila+1).
    const int haciaElPeon = atacante == Color::Blanco ? -1 : +1;
    for (int dc : {-1, +1}) {
        const Casilla s = desplazar(c, dc, haciaElPeon);
        if (s != SIN_CASILLA && en(s).es(atacante, TipoPieza::Peon)) return true;
    }

    for (const auto& d : SALTOS_CABALLO) {
        const Casilla s = desplazar(c, d[0], d[1]);
        if (s != SIN_CASILLA && en(s).es(atacante, TipoPieza::Caballo)) return true;
    }

    for (const auto& d : PASOS_REY) {
        const Casilla s = desplazar(c, d[0], d[1]);
        if (s != SIN_CASILLA && en(s).es(atacante, TipoPieza::Rey)) return true;
    }

    // Piezas de largo alcance: se avanza por el rayo hasta la primera pieza que lo bloquee.
    auto rayoAtaca = [&](const int (&dirs)[4][2], TipoPieza deRayo) {
        for (const auto& d : dirs) {
            for (Casilla s = desplazar(c, d[0], d[1]); s != SIN_CASILLA; s = desplazar(s, d[0], d[1])) {
                const Pieza p = en(s);
                if (p.vacia()) continue;
                if (p.color == atacante && (p.tipo == deRayo || p.tipo == TipoPieza::Dama)) return true;
                break;  // cualquier otra pieza bloquea el rayo
            }
        }
        return false;
    };
    return rayoAtaca(DIAGONALES, TipoPieza::Alfil) || rayoAtaca(RECTAS, TipoPieza::Torre);
}

TipoPieza Posicion::atacanteMenor(Casilla c, Color atacante) const {
    // Se revisa en orden de valor creciente y se devuelve el primer tipo que ataca.
    const int haciaElPeon = atacante == Color::Blanco ? -1 : +1;
    for (int dc : {-1, +1}) {
        const Casilla s = desplazar(c, dc, haciaElPeon);
        if (s != SIN_CASILLA && en(s).es(atacante, TipoPieza::Peon)) return TipoPieza::Peon;
    }
    for (const auto& d : SALTOS_CABALLO) {
        const Casilla s = desplazar(c, d[0], d[1]);
        if (s != SIN_CASILLA && en(s).es(atacante, TipoPieza::Caballo)) return TipoPieza::Caballo;
    }
    // Primera pieza en cada rayo: puede ser alfil/torre (según el rayo) o dama.
    bool hayDama = false;
    auto revisarRayos = [&](const int (&dirs)[4][2], TipoPieza deRayo) {
        bool hayDeRayo = false;
        for (const auto& d : dirs) {
            for (Casilla s = desplazar(c, d[0], d[1]); s != SIN_CASILLA; s = desplazar(s, d[0], d[1])) {
                const Pieza p = en(s);
                if (p.vacia()) continue;
                if (p.color == atacante && p.tipo == deRayo) hayDeRayo = true;
                if (p.color == atacante && p.tipo == TipoPieza::Dama) hayDama = true;
                break;
            }
        }
        return hayDeRayo;
    };
    if (revisarRayos(DIAGONALES, TipoPieza::Alfil)) return TipoPieza::Alfil;
    if (revisarRayos(RECTAS, TipoPieza::Torre)) return TipoPieza::Torre;
    if (hayDama) return TipoPieza::Dama;
    for (const auto& d : PASOS_REY) {
        const Casilla s = desplazar(c, d[0], d[1]);
        if (s != SIN_CASILLA && en(s).es(atacante, TipoPieza::Rey)) return TipoPieza::Rey;
    }
    return TipoPieza::Ninguna;
}

bool Posicion::enJaque(Color c) const {
    const Casilla r = rey(c);
    return r != SIN_CASILLA && atacada(r, opuesto(c));
}

Posicion Posicion::aplicar(const Movimiento& m) const {
    Posicion r = *this;
    const Pieza pieza = en(m.desde);

    r.vaciar(m.desde);
    if (m.alPaso) {
        // El peón capturado al paso no está en la casilla de destino, sino "al lado" del
        // peón que captura: misma columna que el destino, misma fila que el origen.
        r.vaciar(crearCasilla(columnaDe(m.hasta), filaDe(m.desde)));
    }
    r.colocar(m.hasta, m.esPromocion() ? Pieza{m.promocion, pieza.color} : pieza);

    if (m.enroque) {
        // El rey ya se movió dos columnas; falta mover la torre al otro lado del rey.
        const int fila = filaDe(m.desde);
        const bool corto = columnaDe(m.hasta) == 6;
        const Casilla torreDesde = crearCasilla(corto ? 7 : 0, fila);
        const Casilla torreHasta = crearCasilla(corto ? 5 : 3, fila);
        r.colocar(torreHasta, r.en(torreDesde));
        r.vaciar(torreDesde);
    }

    r.enroques_ &= static_cast<std::uint8_t>(~(enroquesQueSePierden(m.desde) | enroquesQueSePierden(m.hasta)));
    r.alPaso_ = m.doblePaso ? (m.desde + m.hasta) / 2 : SIN_CASILLA;
    r.regla50_ = (pieza.tipo == TipoPieza::Peon || m.captura) ? 0 : regla50_ + 1;
    if (turno_ == Color::Negro) ++r.numeroJugada_;
    r.turno_ = opuesto(turno_);
    return r;
}

bool Posicion::mismoEstado(const Posicion& otra) const {
    return tablero_ == otra.tablero_ && turno_ == otra.turno_ && enroques_ == otra.enroques_ &&
           alPaso_ == otra.alPaso_;
}

}  // namespace ajedrez
