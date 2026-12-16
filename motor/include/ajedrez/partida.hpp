// Partida: posición actual + historial + detección de fin de partida.
//
// Es la clase que usarán la interfaz (Modo Asistente, Modo Juego, Modo Demo) y el hilo de
// comunicación con el microcontrolador. Concentra las reglas de fin de partida del
// enunciado (sección IV):
//   - jaque mate: el bando en turno no tiene jugadas legales y está en jaque;
//   - ahogado: no tiene jugadas legales y NO está en jaque (tablas);
//   - triple repetición: la misma posición aparece por tercera vez, contando la inicial.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "ajedrez/movimiento.hpp"
#include "ajedrez/posicion.hpp"
#include "ajedrez/repeticion.hpp"

namespace ajedrez {

enum class EstadoPartida {
    EnCurso,
    JaqueMate,          // gana el bando que NO está en turno
    Ahogado,            // tablas
    TripleRepeticion,   // tablas
};

const char* descripcionEstado(EstadoPartida e);

class Partida {
public:
    explicit Partida(const Posicion& inicial = Posicion::inicial());

    const Posicion& posicion() const { return actual_; }
    const Posicion& posicionInicial() const { return inicial_; }
    EstadoPartida estado() const { return estado_; }
    bool terminada() const { return estado_ != EstadoPartida::EnCurso; }

    // Ganador si hubo mate; nada si la partida sigue o terminó en tablas.
    std::optional<Color> ganador() const;

    std::vector<Movimiento> movimientosLegales() const;

    // Intenta jugar desde -> hasta. Devuelve el movimiento aplicado (con banderas completas)
    // o nada si la jugada es ilegal o la partida ya terminó. En una promoción hay que indicar
    // la pieza elegida: sin ella la jugada no se acepta (la interfaz debe preguntar).
    std::optional<Movimiento> jugar(Casilla desde, Casilla hasta,
                                    TipoPieza promocion = TipoPieza::Ninguna);
    std::optional<Movimiento> jugar(const Movimiento& m);
    // Jugada escrita por el usuario: notación algebraica en español ("Cf3", "O-O", "e8=D")
    // o de coordenadas ("g1f3", "e7e8q").
    std::optional<Movimiento> jugarTexto(const std::string& texto);

    // Botón "Saltar turno" del Modo Asistente: cambia el bando en turno, anula el al paso
    // pendiente y empieza una nueva posición de prueba con historial reiniciado.
    // Se rechaza (devuelve false) si el bando en turno está en jaque, porque al ceder el turno
    // el rival podría "capturar" al rey: la posición resultante sería ilegal.
    bool saltarTurno();

    // Cuántas veces ha aparecido la posición actual (1 = primera vez).
    int repeticionesActual() const;

    const std::vector<Movimiento>& jugadas() const { return jugadas_; }
    // Las mismas jugadas en notación algebraica ("e4", "Cf3", "O-O"), para la pestaña Jugadas.
    const std::vector<std::string>& jugadasSan() const { return jugadasSan_; }
    const std::vector<ClaveRepeticion>& historial() const { return historial_; }

private:
    void reiniciarDesde(const Posicion& p);
    void actualizarEstado();

    Posicion inicial_;
    Posicion actual_;
    std::vector<Movimiento> jugadas_;
    std::vector<std::string> jugadasSan_;
    // Clave de cada posición desde la inicial (incluida). historial_.back() es la actual.
    std::vector<ClaveRepeticion> historial_;
    EstadoPartida estado_ = EstadoPartida::EnCurso;
};

}  // namespace ajedrez
