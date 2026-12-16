// Notación algebraica estándar (SAN) en español, la que usa la interfaz: "Cf3", "exd5",
// "O-O", "e8=D", "Dxf7#".
//
// Letras de las piezas en español: R = rey, D = dama, T = torre, A = alfil, C = caballo.
// Los peones no llevan letra.
#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "ajedrez/movimiento.hpp"
#include "ajedrez/posicion.hpp"

namespace ajedrez {

// Letra española de una pieza ("C" para caballo); vacía para el peón.
std::string letraEspanol(TipoPieza t);

// Escribe una jugada LEGAL de la posición en notación algebraica. Agrega "+" si da jaque y
// "#" si da mate, y desambigua ("Cbd2", "T1e2") cuando dos piezas iguales pueden llegar.
std::string aSan(const Posicion& pos, const Movimiento& m);

// Lee lo que escribe el usuario: notación algebraica en español ("Cf3", "exd5", "O-O",
// "0-0", "e8=D", "e8D") o de coordenadas ("g1f3", "e7e8q"). Ignora "+", "#", "!" y "?".
// Devuelve la jugada legal con sus banderas, o nada si es ilegal o ambigua.
std::optional<Movimiento> leerJugada(const Posicion& pos, std::string_view texto);

}  // namespace ajedrez
