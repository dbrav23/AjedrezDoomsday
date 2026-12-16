// Evaluación estática: cuánto vale una posición SIN seguir buscando jugadas.
//
// Todas las cantidades están en centipeones (100 = un peón) y se dan desde el punto de vista
// del bando EN TURNO: positivo = bueno para quien mueve. Así la búsqueda (negamax) solo
// tiene que cambiar el signo al pasar de un bando al otro.
//
// Cada nivel de dificultad usa un conjunto distinto de criterios (sección V del enunciado):
//   Básico:   material.
//   Medio:    material + amenazas.
//   Avanzado: material + amenazas + seguridad del rey + movilidad + control del tablero
//             + desarrollo de piezas (en la apertura y el medio juego).
// La evaluación devuelve el DESGLOSE por criterio, para poder explicar cada decisión.
#pragma once

#include <string>

#include "ajedrez/posicion.hpp"

namespace ajedrez {

enum class Nivel { Basico = 1, Medio = 2, Avanzado = 3 };

const char* nombreNivel(Nivel n);

// Qué criterios entran en la evaluación (el material siempre entra).
struct Criterios {
    bool amenazas = false;
    bool seguridadRey = false;
    bool movilidad = false;
    bool control = false;
    bool desarrollo = false;
};

Criterios criteriosDeNivel(Nivel n);

struct DesgloseEvaluacion {
    int material = 0;
    int amenazas = 0;
    int seguridadRey = 0;
    int movilidad = 0;
    int control = 0;
    int desarrollo = 0;

    int total() const { return material + amenazas + seguridadRey + movilidad + control + desarrollo; }
    // El mismo desglose visto por el otro bando.
    DesgloseEvaluacion negado() const {
        return {-material, -amenazas, -seguridadRey, -movilidad, -control, -desarrollo};
    }
    // Texto corto para la interfaz: "material +300, amenazas -50, ...". Omite los términos en 0.
    std::string aTexto() const;
};

// Valor de cada pieza en centipeones. El rey no tiene valor de material (el mate se trata
// en la búsqueda). Fuente: T. Michniewski, "Simplified Evaluation Function"
// (chessprogramming.org), proporcional a la escala clásica 1-3-3-5-9.
int valorPieza(TipoPieza t);

// Material de las blancas menos el de las negras (centipeones). Útil para el marcador de la
// interfaz ("+2" = las blancas tienen dos peones de ventaja).
int materialBlancasMenosNegras(const Posicion& pos);

// Evalúa la posición con los criterios indicados, desde el punto de vista del bando en turno.
DesgloseEvaluacion evaluar(const Posicion& pos, const Criterios& criterios);

}  // namespace ajedrez
