# AjedrezDoomsday
Proyecto de microcontroladores y microprocesadores sobre un ajedrez con interfaz gráfica, control de dificultad, Realizado con raspberry pi y conexión entre microprocesador-microprocesador. 

## Software de la Raspberry Pi

- **C++17:** motor de reglas y de decisión (`motor/`).
- **Python:** interfaz gráfica, comunicación con el microcontrolador y modalidades. Usa el
  motor a través del módulo `ajedrez` (pybind11): Python no reimplementa reglas.

(El profesor autorizó combinar C++ y Python; ver `documentacion/motor/analisis_y_plan.md`, sección 2.)

## Estructura del repositorio

```
instalar.sh, jugar.sh  Instalar y abrir el ajedrez en la Raspberry Pi (o Linux)
instalar.bat, jugar.bat  Lo mismo en Windows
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

## Instalar y jugar

### Raspberry Pi 5 (Raspberry Pi OS Bookworm, 64 bits) o cualquier Linux con apt

```bash
git clone https://github.com/dbrav23/AjedrezDoomsday.git
cd AjedrezDoomsday
./instalar.sh      # una sola vez (y otra vez después de cada git pull que cambie el motor)
./jugar.sh         # abre la ventana; también queda "Ajedrez" en el menú, en Juegos
```

`instalar.sh` instala con apt lo que falte (g++, CMake, `python3-venv` y las bibliotecas de
Qt), crea el entorno virtual `.venv` dentro del repositorio, compila el motor en C++ e instala
PySide6. Raspberry Pi OS no deja usar `pip` fuera de un entorno virtual
(error "externally-managed-environment"), por eso todo queda en `.venv`. La primera vez tarda
unos minutos, sobre todo la compilación del motor. `./jugar.sh --pruebas` corre las pruebas
automáticas con lo instalado (por SSH, sin pantalla, también funciona).

En Bookworm, pip instala PySide6 6.8.0.2: las versiones más nuevas para ARM piden una glibc
más reciente que la de Bookworm (2.36). Esa versión pasa todas las pruebas de la interfaz.

### Windows (para probar en la computadora)

Doble clic en `instalar.bat` (una vez) y luego en `jugar.bat`. Hace falta Python 3.9 o más
nuevo y "Build Tools for Visual Studio" con la carga "Desarrollo para el escritorio con C++".

PySide6 y el motor compilado no se guardan en el repositorio: pesan cientos de MB, son
distintos para la Pi (ARM) y para Windows (x86), y GitHub no acepta archivos de más de
100 MB. Los scripts los descargan y compilan en cada máquina.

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
