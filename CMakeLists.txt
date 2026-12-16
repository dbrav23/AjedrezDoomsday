# AjedrezDoomsday: software de la Raspberry Pi (C++17).
#
# Compilar y probar:
#   cmake -S . -B build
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

if(AJEDREZ_PRUEBAS)
  enable_testing()
endif()

add_subdirectory(motor)
add_subdirectory(herramientas)
