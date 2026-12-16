#include "ajedrez/partida.hpp"

#include <algorithm>

#include "ajedrez/generador.hpp"

namespace ajedrez {

const char* descripcionEstado(EstadoPartida e) {
    switch (e) {
        case EstadoPartida::EnCurso: return "partida en curso";
        case EstadoPartida::JaqueMate: return "jaque mate";
        case EstadoPartida::Ahogado: return "tablas por ahogado";
        case EstadoPartida::TripleRepeticion: return "tablas por triple repetición";
    }
    return "?";
}

Partida::Partida(const Posicion& inicial) { reiniciarDesde(inicial); }

void Partida::reiniciarDesde(const Posicion& p) {
    inicial_ = p;
    actual_ = p;
    jugadas_.clear();
    historial_.clear();
    historial_.push_back(claveRepeticion(p));  // la posición inicial cuenta para la repetición
    actualizarEstado();
}

std::optional<Color> Partida::ganador() const {
    if (estado_ != EstadoPartida::JaqueMate) return std::nullopt;
    return opuesto(actual_.turno());  // el que está en turno recibió el mate
}

std::vector<Movimiento> Partida::movimientosLegales() const {
    if (terminada()) return {};
    return generarLegales(actual_);
}

std::optional<Movimiento> Partida::jugar(Casilla desde, Casilla hasta, TipoPieza promocion) {
    if (terminada()) return std::nullopt;
    const std::optional<Movimiento> m = buscarLegal(actual_, desde, hasta, promocion);
    if (!m) return std::nullopt;

    actual_ = actual_.aplicar(*m);
    jugadas_.push_back(*m);
    historial_.push_back(claveRepeticion(actual_));
    actualizarEstado();
    return m;
}

std::optional<Movimiento> Partida::jugar(const Movimiento& m) {
    return jugar(m.desde, m.hasta, m.promocion);
}

std::optional<Movimiento> Partida::jugarTexto(const std::string& texto) {
    const std::optional<Movimiento> m = Movimiento::desdeTexto(texto);
    if (!m) return std::nullopt;
    return jugar(*m);
}

bool Partida::saltarTurno() {
    if (actual_.enJaque()) return false;
    Posicion p = actual_;
    p.fijarTurno(opuesto(p.turno()));
    p.fijarAlPaso(SIN_CASILLA);  // "caduca cualquier captura al paso pendiente"
    reiniciarDesde(p);
    return true;
}

int Partida::repeticionesActual() const {
    const ClaveRepeticion actual = historial_.back();
    return static_cast<int>(std::count(historial_.begin(), historial_.end(), actual));
}

void Partida::actualizarEstado() {
    // Primero mate/ahogado: si no hay jugadas legales, eso decide la partida.
    if (generarLegales(actual_).empty()) {
        estado_ = actual_.enJaque() ? EstadoPartida::JaqueMate : EstadoPartida::Ahogado;
        return;
    }
    estado_ = repeticionesActual() >= 3 ? EstadoPartida::TripleRepeticion : EstadoPartida::EnCurso;
}

}  // namespace ajedrez
