# Biblioteca del motor: reglas, estado de la partida y (más adelante) búsqueda y evaluación.
# No depende de Qt ni del puerto serie, para poder probarla sola en cualquier PC.
add_library(ajedrez_motor
  src/tipos.cpp
  src/posicion.cpp
  src/generador.cpp
  src/repeticion.cpp
  src/partida.cpp
  src/asistente.cpp
  src/notacion.cpp
  src/evaluacion.cpp
  src/busqueda.cpp
)
target_include_directories(ajedrez_motor PUBLIC include)
# Código independiente de la posición: permite enlazar la biblioteca dentro del módulo de Python.
set_target_properties(ajedrez_motor PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Advertencias estrictas: atrapan muchos errores antes de llegar a la Pi.
if(MSVC)
  target_compile_options(ajedrez_motor PUBLIC /utf-8 PRIVATE /W4)
else()
  target_compile_options(ajedrez_motor PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
endif()

if(AJEDREZ_PRUEBAS)
  add_executable(pruebas_motor
    pruebas/main.cpp
    pruebas/prueba_posicion.cpp
    pruebas/prueba_generador.cpp
    pruebas/prueba_partida.cpp
    pruebas/prueba_asistente.cpp
    pruebas/prueba_notacion.cpp
    pruebas/prueba_evaluacion.cpp
    pruebas/prueba_busqueda.cpp
  )
  target_link_libraries(pruebas_motor PRIVATE ajedrez_motor)
  add_test(NAME pruebas_motor COMMAND pruebas_motor)
endif()
