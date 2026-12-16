// Tipos básicos del motor de ajedrez: colores, piezas, casillas y derechos de enroque.
//
// Convención de casillas (la misma en todo el proyecto):
//   índice = fila * 8 + columna, con columna 0..7 = a..h y fila 0..7 = 1..8.
//   a1 = 0, b1 = 1, ..., h1 = 7, a2 = 8, ..., h8 = 63.
// Así "subir una fila" es sumar 8 y "moverse a la derecha" es sumar 1.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace ajedrez {

enum class Color : std::uint8_t { Blanco = 0, Negro = 1 };

constexpr Color opuesto(Color c) {
    return c == Color::Blanco ? Color::Negro : Color::Blanco;
}

// El orden importa: se usa como índice en tablas (valores, Zobrist).
enum class TipoPieza : std::uint8_t { Ninguna = 0, Peon, Caballo, Alfil, Torre, Dama, Rey };

struct Pieza {
    TipoPieza tipo = TipoPieza::Ninguna;
    Color color = Color::Blanco;

    constexpr bool vacia() const { return tipo == TipoPieza::Ninguna; }
    constexpr bool es(Color c, TipoPieza t) const { return tipo == t && color == c; }
    friend constexpr bool operator==(const Pieza& a, const Pieza& b) {
        // Dos casillas vacías son iguales sin importar el color guardado.
        return a.tipo == b.tipo && (a.vacia() || a.color == b.color);
    }
    friend constexpr bool operator!=(const Pieza& a, const Pieza& b) { return !(a == b); }
};

// Una casilla es un entero 0..63; SIN_CASILLA indica "ninguna" (por ejemplo, sin al paso).
using Casilla = int;
constexpr Casilla SIN_CASILLA = -1;

constexpr int columnaDe(Casilla c) { return c % 8; }
constexpr int filaDe(Casilla c) { return c / 8; }
constexpr Casilla crearCasilla(int columna, int fila) { return fila * 8 + columna; }
constexpr bool dentroDelTablero(int columna, int fila) {
    return columna >= 0 && columna < 8 && fila >= 0 && fila < 8;
}

// Devuelve la casilla desplazada (dc columnas, df filas) o SIN_CASILLA si se sale del tablero.
constexpr Casilla desplazar(Casilla c, int dc, int df) {
    const int col = columnaDe(c) + dc;
    const int fil = filaDe(c) + df;
    return dentroDelTablero(col, fil) ? crearCasilla(col, fil) : SIN_CASILLA;
}

// Derechos de enroque como banderas de bits (se combinan con |).
enum Enroque : std::uint8_t {
    ENROQUE_NINGUNO = 0,
    ENROQUE_BLANCO_CORTO = 1,  // K en FEN
    ENROQUE_BLANCO_LARGO = 2,  // Q en FEN
    ENROQUE_NEGRO_CORTO = 4,   // k en FEN
    ENROQUE_NEGRO_LARGO = 8,   // q en FEN
    ENROQUE_TODOS = 15,
};

// Conversión entre casillas y texto ("e4" <-> 28).
std::string nombreCasilla(Casilla c);
Casilla leerCasilla(std::string_view texto);  // SIN_CASILLA si el texto no es válido

// Letra FEN de una pieza: mayúscula para blancas ("N"), minúscula para negras ("n").
char letraFen(Pieza p);
// Nombre legible en español ("caballo"), para mensajes de la interfaz.
const char* nombrePieza(TipoPieza t);
const char* nombreColor(Color c);

}  // namespace ajedrez
