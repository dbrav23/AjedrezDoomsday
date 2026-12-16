// Clave de repetición de una posición (hash de Zobrist).
//
// Idea: a cada "hecho" de la posición (pieza X en casilla Y, turno de negras, derecho de
// enroque K, al paso en columna e) se le asigna un número aleatorio de 64 bits fijo.
// La clave es el XOR de los números de los hechos presentes. Dos posiciones con el mismo
// estado dan la misma clave; dos distintas chocan con probabilidad ~1/2^64.
//
// Para cumplir la regla del proyecto (sección IV), la columna de al paso solo entra en la
// clave si existe una captura al paso LEGAL. Ejemplo: tras 1.e4 la casilla e3 queda marcada
// en el FEN, pero ningún peón negro puede capturar, así que esa posición es "la misma" que
// sin marca de al paso.
#pragma once

#include <cstdint>

#include "ajedrez/posicion.hpp"

namespace ajedrez {

using ClaveRepeticion = std::uint64_t;

ClaveRepeticion claveRepeticion(const Posicion& pos);

}  // namespace ajedrez
