// Representación de una semijugada (el movimiento de un solo bando).
#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "ajedrez/tipos.hpp"

namespace ajedrez {

struct Movimiento {
    Casilla desde = SIN_CASILLA;
    Casilla hasta = SIN_CASILLA;
    // Pieza elegida al coronar (Caballo, Alfil, Torre o Dama); Ninguna si no es promoción.
    TipoPieza promocion = TipoPieza::Ninguna;

    // Banderas que llena el generador. Sirven a la interfaz (colores, señales especiales)
    // y a la búsqueda (ordenar capturas primero).
    bool captura = false;    // incluye la captura al paso
    bool alPaso = false;     // captura al paso
    bool enroque = false;    // corto o largo; se distingue por la columna de destino del rey
    bool doblePaso = false;  // avance de dos casillas de un peón (habilita al paso)

    bool esPromocion() const { return promocion != TipoPieza::Ninguna; }

    // Notación de coordenadas: "e2e4", "e1g1" (enroque corto), "e7e8q" (promoción a dama).
    std::string aTexto() const;

    // Lee la notación de coordenadas. Solo llena desde/hasta/promoción: las banderas las
    // completa Partida::jugar al buscar la jugada en la lista de movimientos legales.
    static std::optional<Movimiento> desdeTexto(std::string_view texto);

    // Dos movimientos son "el mismo" si coinciden origen, destino y pieza de promoción.
    friend bool operator==(const Movimiento& a, const Movimiento& b) {
        return a.desde == b.desde && a.hasta == b.hasta && a.promocion == b.promocion;
    }
    friend bool operator!=(const Movimiento& a, const Movimiento& b) { return !(a == b); }
};

}  // namespace ajedrez
