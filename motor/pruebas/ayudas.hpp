// Funciones de apoyo compartidas por las pruebas.
#pragma once

#include <string>

#include "ajedrez/generador.hpp"
#include "ajedrez/posicion.hpp"
#include "prueba.hpp"

// Lee un FEN que la prueba asume válido; si no lo es, reporta el error y devuelve la inicial.
inline ajedrez::Posicion fen(const std::string& texto) {
    ajedrez::LecturaFen r = ajedrez::Posicion::desdeFen(texto);
    if (!r.ok()) {
        prueba::reportarFallo(__FILE__, __LINE__, "FEN inválido en la prueba: " + texto + " -> " + r.error);
        return ajedrez::Posicion::inicial();
    }
    return *r.posicion;
}

// Aplica una jugada en notación "e2e4" buscándola entre las legales. Si no es legal,
// reporta el fallo y devuelve la posición sin cambios.
inline ajedrez::Posicion jugar(const ajedrez::Posicion& p, const std::string& texto) {
    const auto m = ajedrez::Movimiento::desdeTexto(texto);
    if (m) {
        const auto legal = ajedrez::buscarLegal(p, m->desde, m->hasta, m->promocion);
        if (legal) return p.aplicar(*legal);
    }
    prueba::reportarFallo(__FILE__, __LINE__, "jugada ilegal en la prueba: " + texto + " en " + p.aFen());
    return p;
}

inline ajedrez::Casilla cas(const char* nombre) { return ajedrez::leerCasilla(nombre); }
