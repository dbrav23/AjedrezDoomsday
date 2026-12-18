// Búsqueda de la mejor jugada: negamax con poda alfa-beta, por nivel de dificultad.
//
// Intuición: se construye el árbol de jugadas legales hasta cierta cantidad de semijugadas.
// En las hojas se evalúa la posición (evaluacion.hpp). Hacia arriba, cada bando elige lo
// mejor para sí, suponiendo que el rival también lo hará (minimax). Negamax es minimax
// escrito con una sola función: valor(nodo) = máximo de ( -valor(hijo) ).
// Alfa-beta da EXACTAMENTE el mismo resultado, pero deja de explorar una rama en cuanto
// demuestra que no puede cambiar la decisión.
//
// Niveles (sección V del enunciado):
//   Básico   1 semijugada   material
//   Medio    2 semijugadas  material + amenazas
//   Avanzado 3 semijugadas  todos los criterios + quiescencia (sigue las capturas en las
//                           hojas para no cortar un intercambio a la mitad)
//
// Requisitos del proyecto que se cumplen aquí:
//   - Una variante que termina en mate o tablas (ahogado, triple repetición) concluye allí.
//   - La búsqueda se puede cancelar desde otro hilo (Detener) para pausar el Modo Demo.
//   - Devuelve TODAS las alternativas de la raíz con su valor exacto, la línea esperada y el
//     desglose de la evaluación, para explicar la decisión ante el profesor.
//   - Desde el nivel Medio, devuelve también TODAS las respuestas del rival a la jugada elegida
//     con la réplica propia ("defensas"), para explicar, por ejemplo, un mate en dos.
#pragma once

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

#include "ajedrez/evaluacion.hpp"
#include "ajedrez/movimiento.hpp"
#include "ajedrez/posicion.hpp"
#include "ajedrez/repeticion.hpp"

namespace ajedrez {

class Partida;

// Bandera de cancelación compartida entre el hilo de la interfaz y el hilo del motor.
// Es atómica: un hilo puede activarla mientras el otro la lee, sin candados.
class Detener {
public:
    void activar() { bandera_.store(true, std::memory_order_relaxed); }
    void reiniciar() { bandera_.store(false, std::memory_order_relaxed); }
    bool activo() const { return bandera_.load(std::memory_order_relaxed); }

private:
    std::atomic<bool> bandera_{false};
};

struct ConfiguracionBusqueda {
    Nivel nivel = Nivel::Basico;
    int profundidad = 1;          // semijugadas que SIEMPRE se completan (salvo cancelación)
    int profundidadMaxima = 1;    // si es mayor, se profundiza de a 1 mientras haya tiempo
    int tiempoMaximoMs = 0;       // 0 = sin límite. Solo corta iteraciones por encima de "profundidad"
    bool quiescencia = false;     // en las hojas, seguir las capturas hasta que la posición se calme
    Criterios criterios;          // qué entra en la evaluación
};

ConfiguracionBusqueda configuracionDeNivel(Nivel n);

// Valores de mate: VALOR_MATE - (semijugadas hasta el mate). Cuanto antes el mate, mayor el
// valor; así el motor prefiere el mate más corto y retrasa el propio lo más posible.
constexpr int VALOR_MATE = 100000;
constexpr int UMBRAL_MATE = VALOR_MATE - 1000;
inline bool esValorDeMate(int v) { return v >= UMBRAL_MATE || v <= -UMBRAL_MATE; }
// Jugadas completas hasta el mate (positivo: damos mate; negativo: lo recibimos).
int jugadasHastaMate(int valor);

// Una alternativa de la raíz, con todo lo necesario para justificarla.
struct VarianteAnalizada {
    Movimiento jugada;
    std::string san;                   // "Cf3"
    int valor = 0;                     // centipeones, punto de vista del bando que decide
    std::vector<Movimiento> linea;     // jugada + respuesta esperada del rival + réplica…
    std::vector<std::string> lineaSan; // la misma línea en notación algebraica
    DesgloseEvaluacion hoja;           // evaluación al final de la línea (bando que decide)
    int balanceInmediato = 0;          // material ganado con la propia jugada
    int materialMinimo = 0;            // peor balance de material a lo largo de la línea
    int materialFinal = 0;             // balance de material al final de la línea
    int entrega = 0;                   // material entregado a propósito (<= 0): el rival captura
                                       // la pieza que el bando que decide acaba de mover
    bool combinacion = false;          // entrega material y lo recupera con ganancia o mate
    std::string final;                 // "", "mate", "ahogado" o "triple repetición"
};

struct ResultadoBusqueda {
    bool hayJugada = false;            // false si la posición ya no tiene jugadas legales
    Movimiento mejor;
    std::string mejorSan;
    int valor = 0;
    Nivel nivel = Nivel::Basico;
    Color bando = Color::Blanco;       // quién decide
    int profundidadAlcanzada = 0;      // semijugadas completas
    std::uint64_t nodos = 0;           // posiciones visitadas
    double segundos = 0.0;
    bool cancelada = false;            // se activó Detener: la interfaz debe descartar el resultado
    std::vector<VarianteAnalizada> alternativas;  // de mejor a peor

    // Respuestas posibles del rival a la jugada elegida (solo si se buscó a 2 semijugadas o
    // más). Cada una es una línea completa desde la raíz: elegida, defensa, réplica propia…
    // El valor sigue siendo el del bando que decide. Orden: primero la mejor defensa para el
    // rival (la que el motor espera), que vale lo mismo que la jugada elegida.
    // Es una verificación para explicar la decisión: sus posiciones no se suman a "nodos".
    std::vector<VarianteAnalizada> defensas;

    // Texto en español para la pestaña "Análisis" (todas las alternativas si max = 0).
    std::string explicacion(std::size_t maxAlternativas = 0) const;

    // Por qué se eligió la jugada, en pocas frases: comparación con la siguiente alternativa,
    // material inmediato (Básico), capturas cuyo beneficio se pierde tras la respuesta del
    // rival (Medio y Avanzado), y mate o combinación con sus defensas (Avanzado).
    std::string porQue() const;
};

// "+720 cp", "mate en 2" o "recibe mate en 1".
std::string textoValor(int valor);

// Busca la mejor jugada. "historial" son las claves de las posiciones ya jugadas en la
// partida (incluida la actual), para detectar la triple repetición dentro de las variantes.
ResultadoBusqueda buscar(const Posicion& pos, const std::vector<ClaveRepeticion>& historial,
                         const ConfiguracionBusqueda& configuracion, const Detener* detener = nullptr);

// Atajo: busca en la posición actual de la partida con la configuración del nivel.
ResultadoBusqueda buscar(const Partida& partida, Nivel nivel, const Detener* detener = nullptr);

}  // namespace ajedrez
