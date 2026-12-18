# AjedrezDoomsday
Proyecto de microcontroladores y microprocesadores sobre un ajedrez con interfaz gráfica, control de dificultad, Realizado con raspberry pi y conexión entre microprocesador-microprocesador. 

## Software de la Raspberry Pi

- **C++17:** motor de reglas y de decisión (`motor/`).
- **Python:** interfaz gráfica, comunicación con el microcontrolador y modalidades. Usa el
  motor a través del módulo `ajedrez` (pybind11): Python no reimplementa reglas.

(El profesor autorizó combinar C++ y Python; ver `documentacion/motor/analisis_y_plan.md`, sección 2.)

## Estructura del repositorio

```
motor/                 Motor en C++: reglas, estado, asistente, notación, evaluación y búsqueda
  include/ajedrez/       Cabeceras públicas (lo que ven los demás módulos)
  src/                   Implementación
  pruebas/               Pruebas automáticas (perft de referencia, reglas especiales, fin de partida)
enlace_python/         Puente C++ → Python: módulo "ajedrez" (pybind11)
  pruebas/               Pruebas del módulo desde Python
interfaz_grafica/      Interfaz del grupo (PySide6)
  main.py                Punto de entrada: abre la ventana
  conexion_motor.py      Única puerta entre la interfaz y el motor en C++
  interfaz/              Ventana, tablero, controles, tema, piezas y fuentes
  pruebas/               Pruebas de la ventana real con el motor conectado
consola/               ajedrez_cli: probar el motor desde la terminal, sin interfaz
documentacion/         Análisis, planes y notas del proyecto
  motor/                 Motor de decisión (rol 5)
```

## Abrir la interfaz

```bash
python -m pip install .                            # compila el motor y lo instala como módulo "ajedrez"
python -m pip install -r interfaz_grafica/requirements.txt  # PySide6
python interfaz_grafica/main.py
```

Hace falta CMake y un compilador de C++ (Windows: Build Tools for Visual Studio; Raspberry Pi
OS: `sudo apt install cmake g++ python3-dev`). Más detalles en `interfaz_grafica/LEEME.md`.

## Compilar y probar

```bash
# Raspberry Pi OS / Ubuntu: sudo apt install cmake g++ python3-dev pybind11-dev
cmake -S . -B build -DAJEDREZ_PYTHON=ON
cmake --build build -j
ctest --test-dir build --output-on-failure        # pruebas de C++ y de Python
./build/consola/ajedrez_cli perft 5          # debe dar 4865609
./build/consola/ajedrez_cli analizar avanzado "r5k1/5ppp/8/8/8/8/4RPPP/4R1K1 w - - 0 1"
./build/consola/ajedrez_cli demo avanzado basico   # el motor juega con ambos bandos
```

## Usar el motor desde Python

```python
# PYTHONPATH=build/enlace_python python3
import ajedrez
partida = ajedrez.Partida()
partida.jugar("e4")                                              # también "Cf3", "O-O", "e2e4"
destinos = ajedrez.clasificar_destinos(partida.posicion, "g8")  # rojo/verde/amarillo
resultado = ajedrez.buscar(partida, ajedrez.Nivel.AVANZADO)     # llamarlo en un hilo aparte
print(resultado.mejor_san, resultado.explicacion())
```

Niveles (sección V del enunciado): Básico 1 semijugada (material), Medio 2 semijugadas
(material + amenazas), Avanzado 3 semijugadas (material, amenazas, seguridad del rey,
movilidad, control del tablero, desarrollo de piezas; sigue las capturas en las hojas). Detalles en
`documentacion/motor/analisis_y_plan.md`.

Sin `-DAJEDREZ_PYTHON=ON` se compila solo la parte C++. Si pybind11 no está instalado,
CMake lo descarga de GitHub.
