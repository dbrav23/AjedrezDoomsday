// Desplazamientos (columna, fila) de cada tipo de pieza. Uso interno del motor.
#pragma once

namespace ajedrez::direcciones {

constexpr int SALTOS_CABALLO[8][2] = {{1, 2}, {2, 1}, {2, -1}, {1, -2},
                                      {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}};
constexpr int PASOS_REY[8][2] = {{1, 0}, {1, 1}, {0, 1}, {-1, 1},
                                 {-1, 0}, {-1, -1}, {0, -1}, {1, -1}};
constexpr int DIAGONALES[4][2] = {{1, 1}, {-1, 1}, {-1, -1}, {1, -1}};
constexpr int RECTAS[4][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};

}  // namespace ajedrez::direcciones
