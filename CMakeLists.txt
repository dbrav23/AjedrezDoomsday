# AjedrezDoomsday: software de la Raspberry Pi.
# Motor y reglas en C++17; interfaz y comunicación en Python, que usan el motor a través
# del módulo "ajedrez" (pybind11).
#
# Instalar solo el módulo de Python (lo que necesita la interfaz):
#   python -m pip install .
#
# Compilar y probar:
#   cmake -S . -B build -DAJEDREZ_PYTHON=ON
#   cmake --build build -j
#   ctest --test-dir build --output-on-failure
cmake_minimum_required(VERSION 3.16)
project(AjedrezDoomsday LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Por defecto compilar optimizado: la búsqueda del nivel Avanzado lo necesita en la Pi.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Tipo de compilación" FORCE)
endif()

option(AJEDREZ_PRUEBAS "Compilar las pruebas del motor" ON)
option(AJEDREZ_HERRAMIENTAS "Compilar ajedrez_cli (consola)" ON)
option(AJEDREZ_PYTHON "Compilar el módulo de Python 'ajedrez' (necesita pybind11 o internet)" OFF)

if(AJEDREZ_PRUEBAS)
  enable_testing()
endif()

add_subdirectory(motor)
if(AJEDREZ_HERRAMIENTAS)
  add_subdirectory(consola)
endif()

if(AJEDREZ_PYTHON)
  add_subdirectory(enlace_python)
endif()
