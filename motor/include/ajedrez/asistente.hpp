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
#include <vector>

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
// origen queda como inválida).
std::array<ClasificacionDestino, 64> clasificarDestinos(const Posicion& pos, Casilla desde);

// Casillas que conviene MARCAR al elegir una pieza: todas las legales (verde o amarillo) y
// las inválidas que están dentro del patrón de movimiento de la pieza (rojo): una casilla
// con pieza propia, el avance bloqueado de un peón, una jugada que dejaría al rey en jaque
// o un enroque no permitido. Las casillas a las que la pieza no podría llegar nunca no se
// incluyen, para no pintar todo el tablero de rojo. Vacío si en "desde" no hay una pieza
// del bando en turno.
struct DestinoMarcado {
    Casilla casilla = SIN_CASILLA;
    ClasificacionDestino clasificacion;
};
std::vector<DestinoMarcado> destinosParaMarcar(const Posicion& pos, Casilla desde);

}  // namespace ajedrez
