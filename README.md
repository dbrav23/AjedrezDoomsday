# AjedrezDoomsday
Proyecto de microcontroladores y microprocesadores sobre un ajedrez con interfaz gráfica, control de dificultad, Realizado con raspberry pi y conexión entre microprocesador-microprocesador. 

## Software de la Raspberry Pi

- **C++17:** motor de reglas y de decisión (`motor/`).
- **Python:** interfaz gráfica, comunicación con el microcontrolador y modalidades. Usa el
  motor a través del módulo `ajedrez` (pybind11): Python no reimplementa reglas.

(El profesor autorizó combinar C++ y Python; ver `docs/motor/analisis_y_plan.md`, sección 2.)

```
motor/          Biblioteca del motor: reglas, estado de la partida, asistente (y luego búsqueda)
  include/ajedrez/   Cabeceras públicas
  src/               Implementación
  tests/             Pruebas automáticas (perft de referencia, reglas especiales, fin de partida)
python/         Módulo de Python "ajedrez" (enlace pybind11) y sus pruebas
herramientas/   ajedrez_cli: probar el motor desde la consola
docs/motor/     Análisis del motor de decisión y plan de trabajo del rol 5
```

### Compilar y probar

```bash
# Raspberry Pi OS / Ubuntu: sudo apt install cmake g++ python3-dev pybind11-dev
cmake -S . -B build -DAJEDREZ_PYTHON=ON
cmake --build build -j
ctest --test-dir build --output-on-failure        # pruebas de C++ y de Python
./build/herramientas/ajedrez_cli perft 5          # debe dar 4865609
```

### Usar el motor desde Python

```python
# PYTHONPATH=build/python python3
import ajedrez
partida = ajedrez.Partida()
partida.jugar("e2", "e4")
destinos = ajedrez.clasificar_destinos(partida.posicion, "g8")  # rojo/verde/amarillo
print(partida.posicion.fen(), partida.estado)
```

Sin `-DAJEDREZ_PYTHON=ON` se compila solo la parte C++. Si pybind11 no está instalado,
CMake lo descarga de GitHub.
