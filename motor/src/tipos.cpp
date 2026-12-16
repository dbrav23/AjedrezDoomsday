#include "ajedrez/tipos.hpp"

#include <cctype>

#include "ajedrez/movimiento.hpp"

namespace ajedrez {

std::string nombreCasilla(Casilla c) {
    if (c < 0 || c > 63) return "-";
    std::string s;
    s += static_cast<char>('a' + columnaDe(c));
    s += static_cast<char>('1' + filaDe(c));
    return s;
}

Casilla leerCasilla(std::string_view texto) {
    if (texto.size() != 2) return SIN_CASILLA;
    const int col = texto[0] - 'a';
    const int fil = texto[1] - '1';
    return dentroDelTablero(col, fil) ? crearCasilla(col, fil) : SIN_CASILLA;
}

char letraFen(Pieza p) {
    char letra = '.';
    switch (p.tipo) {
        case TipoPieza::Peon: letra = 'p'; break;
        case TipoPieza::Caballo: letra = 'n'; break;
        case TipoPieza::Alfil: letra = 'b'; break;
        case TipoPieza::Torre: letra = 'r'; break;
        case TipoPieza::Dama: letra = 'q'; break;
        case TipoPieza::Rey: letra = 'k'; break;
        case TipoPieza::Ninguna: return '.';
    }
    return p.color == Color::Blanco ? static_cast<char>(std::toupper(letra)) : letra;
}

const char* nombrePieza(TipoPieza t) {
    switch (t) {
        case TipoPieza::Peon: return "peón";
        case TipoPieza::Caballo: return "caballo";
        case TipoPieza::Alfil: return "alfil";
        case TipoPieza::Torre: return "torre";
        case TipoPieza::Dama: return "dama";
        case TipoPieza::Rey: return "rey";
        case TipoPieza::Ninguna: break;
    }
    return "ninguna";
}

const char* nombreColor(Color c) { return c == Color::Blanco ? "blancas" : "negras"; }

// ---------------------------------------------------------------------------------------
// Movimiento

std::string Movimiento::aTexto() const {
    std::string s = nombreCasilla(desde) + nombreCasilla(hasta);
    if (esPromocion()) {
        s += letraFen(Pieza{promocion, Color::Negro});  // minúscula, como en UCI
    }
    return s;
}

std::optional<Movimiento> Movimiento::desdeTexto(std::string_view texto) {
    if (texto.size() != 4 && texto.size() != 5) return std::nullopt;
    Movimiento m;
    m.desde = leerCasilla(texto.substr(0, 2));
    m.hasta = leerCasilla(texto.substr(2, 2));
    if (m.desde == SIN_CASILLA || m.hasta == SIN_CASILLA) return std::nullopt;
    if (texto.size() == 5) {
        switch (std::tolower(static_cast<unsigned char>(texto[4]))) {
            case 'q': m.promocion = TipoPieza::Dama; break;
            case 'r': m.promocion = TipoPieza::Torre; break;
            case 'b': m.promocion = TipoPieza::Alfil; break;
            case 'n': m.promocion = TipoPieza::Caballo; break;
            default: return std::nullopt;
        }
    }
    return m;
}

}  // namespace ajedrez
