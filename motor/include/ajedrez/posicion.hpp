// Estado completo de una posición de ajedrez.
//
// Contiene exactamente lo que el enunciado (sección IV) exige comparar para la triple
// repetición, más los contadores de FEN:
//   - ubicación, tipo y bando de cada pieza (tablero de 64 casillas),
//   - bando en turno,
//   - derechos de enroque,
//   - casilla de captura al paso (si el último movimiento fue un doble paso),
//   - contador de semijugadas sin captura ni movimiento de peón y número de jugada (FEN).
//
// Diseño "copiar y aplicar": aplicar() devuelve una posición NUEVA y no modifica la actual.
// Es más simple de razonar que hacer/deshacer, y la posición ocupa menos de 100 bytes,
// así que copiarla es barato para las profundidades que pide el proyecto (1 a 3 semijugadas).
#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "ajedrez/movimiento.hpp"
#include "ajedrez/tipos.hpp"

namespace ajedrez {

// Resultado de leer un FEN: o una posición válida, o un mensaje de error para la interfaz.
// (Se define más abajo, porque contiene una Posicion.)
struct LecturaFen;

class Posicion {
public:
    // Tablero vacío, turno de blancas, sin enroques ni al paso.
    Posicion() = default;

    // Posición inicial reglamentaria.
    static Posicion inicial();

    // Lee una posición en notación FEN y verifica que sea jugable (ver posicion.cpp).
    static LecturaFen desdeFen(std::string_view fen);
    std::string aFen() const;

    // --- Acceso al tablero ---
    Pieza en(Casilla c) const { return tablero_[static_cast<std::size_t>(c)]; }
    void colocar(Casilla c, Pieza p) { tablero_[static_cast<std::size_t>(c)] = p; }
    void vaciar(Casilla c) { tablero_[static_cast<std::size_t>(c)] = Pieza{}; }

    Color turno() const { return turno_; }
    void fijarTurno(Color c) { turno_ = c; }

    std::uint8_t enroques() const { return enroques_; }
    void fijarEnroques(std::uint8_t e) { enroques_ = e; }
    bool puedeEnrocar(Enroque e) const { return (enroques_ & e) != 0; }

    // Casilla "saltada" por el último doble paso (destino de una captura al paso), o SIN_CASILLA.
    Casilla alPaso() const { return alPaso_; }
    void fijarAlPaso(Casilla c) { alPaso_ = c; }

    int semijugadasSinCapturaNiPeon() const { return regla50_; }
    int numeroJugada() const { return numeroJugada_; }

    // --- Consultas de ataque ---
    // Casilla del rey de un bando (SIN_CASILLA si no hay rey, solo en posiciones a medio cargar).
    Casilla rey(Color c) const;
    // ¿Alguna pieza del bando "atacante" ataca la casilla c?
    bool atacada(Casilla c, Color atacante) const;
    // Tipo de la pieza de MENOR valor del bando "atacante" que ataca la casilla c
    // (peón < caballo < alfil < torre < dama < rey), o Ninguna si nadie la ataca.
    // Lo usa la evaluación de amenazas: ¿con qué pieza me pueden capturar?
    TipoPieza atacanteMenor(Casilla c, Color atacante) const;
    // ¿Está en jaque el rey del bando indicado?
    bool enJaque(Color c) const;
    // ¿Está en jaque el bando en turno?
    bool enJaque() const { return enJaque(turno_); }

    // Aplica un movimiento (generado por el generador) y devuelve la posición resultante.
    // NO verifica legalidad: para eso está generarLegales() o Partida::jugar().
    Posicion aplicar(const Movimiento& m) const;

    // Igualdad de "estado de juego" (piezas, turno, enroques, al paso). No compara contadores.
    bool mismoEstado(const Posicion& otra) const;

private:
    std::array<Pieza, 64> tablero_{};
    Color turno_ = Color::Blanco;
    std::uint8_t enroques_ = ENROQUE_NINGUNO;
    Casilla alPaso_ = SIN_CASILLA;
    int regla50_ = 0;
    int numeroJugada_ = 1;
};

struct LecturaFen {
    std::optional<Posicion> posicion;
    std::string error;  // vacío si la lectura fue correcta
    bool ok() const { return posicion.has_value(); }
};

// FEN de la posición inicial reglamentaria.
inline constexpr std::string_view FEN_INICIAL =
    "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

}  // namespace ajedrez
