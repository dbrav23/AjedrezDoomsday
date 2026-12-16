# AjedrezDoomsday
Proyecto de microcontroladores y microprocesadores sobre un ajedrez con interfaz gráfica, control de dificultad, Realizado con raspberry pi y conexión entre microprocesador-microprocesador. 

## Software de la Raspberry Pi (C++17)

El enunciado (sección VII) exige que todo el software de la Pi esté en C/C++ **o** Python,
sin mezclar. El grupo usa **C++** (motor, interfaz Qt y comunicación).

```
motor/          Biblioteca del motor: reglas, estado de la partida, asistente (y luego búsqueda)
  include/ajedrez/   Cabeceras públicas (lo que usan la interfaz y la comunicación)
  src/               Implementación
  tests/             Pruebas automáticas (perft de referencia, reglas especiales, fin de partida)
herramientas/   ajedrez_cli: probar el motor desde la consola
docs/motor/     Análisis del motor de decisión y plan de trabajo del rol 5
```

### Compilar y probar

```bash
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/herramientas/ajedrez_cli perft 5     # debe dar 4865609
./build/herramientas/ajedrez_cli partida     # jugar en consola: e2e4, e7e8q, ...
```

Requisitos: CMake ≥ 3.16 y un compilador C++17 (g++, clang++ o MSVC). En Raspberry Pi OS:
`sudo apt install cmake g++`.
