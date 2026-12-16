// Clasificación de destinos para el Modo Asistente (sección III del enunciado).
//
// Al seleccionar una pieza, la interfaz pinta cada casilla de destino:
//   rojo     -> destino inválido (con el motivo, para mostrarlo al usuario),
//   verde    -> movimiento legal sin captura,
//   amarillo -> captura legal.
// Además se marca si la jugada es especial (enroque, al paso, promoción) para la
// "señal adicional" que pide el enunciado.
#pragma once

#include <array>
#include <string>

#include "ajedrez/posicion.hpp"

namespace ajedrez {

enum class TipoDestino { Invalido, Movimiento, Captura };  // rojo, verde, amarillo

enum class JugadaEspecial { Ninguna, EnroqueCorto, EnroqueLargo, AlPaso, Promocion };

struct ClasificacionDestino {
    TipoDestino tipo = TipoDestino::Invalido;
    JugadaEspecial especial = JugadaEspecial::Ninguna;
    std::string motivo;  // explicación si es inválido; vacío si es legal
};

// Clasifica un destino concreto para la pieza en "desde".
ClasificacionDestino clasificarDestino(const Posicion& pos, Casilla desde, Casilla hasta);

// Clasifica las 64 casillas como destinos de la pieza en "desde" (la propia casilla de
// origen queda como inválida). Pensado para que la interfaz pinte el tablero de una vez.
std::array<ClasificacionDestino, 64> clasificarDestinos(const Posicion& pos, Casilla desde);

}  // namespace ajedrez
