// Generación de movimientos.
//
// Se hace en dos pasos, que es la forma más fácil de explicar y de probar:
//   1. Pseudo-legales: cómo se mueve cada pieza (geometría, casillas ocupadas, enroque,
//      al paso, promoción), sin mirar si el propio rey queda en jaque.
//   2. Legales: se aplica cada pseudo-legal y se descarta si deja al propio rey atacado.
// El paso 2 cubre de una vez las clavadas, salir del jaque y "el rey no puede ir a una
// casilla atacada", sin casos especiales.
#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "ajedrez/movimiento.hpp"
#include "ajedrez/posicion.hpp"

namespace ajedrez {

std::vector<Movimiento> generarPseudoLegales(const Posicion& pos);
std::vector<Movimiento> generarLegales(const Posicion& pos);

// Busca entre los legales el movimiento desde -> hasta (con la promoción indicada).
// Devuelve el movimiento con sus banderas completas, o nada si no es legal.
std::optional<Movimiento> buscarLegal(const Posicion& pos, Casilla desde, Casilla hasta,
                                      TipoPieza promocion = TipoPieza::Ninguna);

// ¿Existe alguna captura al paso legal en esta posición? (Necesario para la triple
// repetición: la casilla de al paso solo cuenta si la captura es realmente posible.)
bool hayAlPasoLegal(const Posicion& pos);

// Perft: cuenta las hojas del árbol de movimientos legales hasta cierta profundidad.
// Es la prueba estándar de un generador: los valores correctos están publicados para
// posiciones conocidas y cualquier error de reglas cambia el conteo.
std::uint64_t perft(const Posicion& pos, int profundidad);

}  // namespace ajedrez
