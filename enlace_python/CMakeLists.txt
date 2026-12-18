# Módulo de Python "ajedrez" (pybind11). Resultado: build/enlace_python/ajedrez.<versión>.so
#
# Uso desde Python:
#   PYTHONPATH=build/enlace_python python3 -c "import ajedrez; print(ajedrez.Posicion.inicial())"
#
# pybind11 se busca instalado (con "pip install ." lo instala pip; con CMake a mano:
# sudo apt install pybind11-dev python3-dev); si no está, se descarga de GitHub.
set(PYBIND11_FINDPYTHON ON)
find_package(Python 3.9 REQUIRED COMPONENTS Interpreter Development.Module)
find_package(pybind11 CONFIG QUIET)
if(NOT pybind11_FOUND)
  include(FetchContent)
  FetchContent_Declare(pybind11
    GIT_REPOSITORY https://github.com/pybind/pybind11.git
    GIT_TAG v2.13.6)
  FetchContent_MakeAvailable(pybind11)
endif()

pybind11_add_module(ajedrez_python ajedrez_py.cpp)
set_target_properties(ajedrez_python PROPERTIES OUTPUT_NAME ajedrez)
target_link_libraries(ajedrez_python PRIVATE ajedrez_motor)

# "pip install ." (scikit-build-core) instala el módulo directamente en site-packages.
if(SKBUILD)
  install(TARGETS ajedrez_python LIBRARY DESTINATION .)
endif()

if(AJEDREZ_PRUEBAS)
  add_test(NAME pruebas_python
    COMMAND ${Python_EXECUTABLE} -m unittest discover -s ${CMAKE_CURRENT_SOURCE_DIR}/pruebas -v)
  set_tests_properties(pruebas_python PROPERTIES
    ENVIRONMENT "PYTHONPATH=$<TARGET_FILE_DIR:ajedrez_python>")
endif()
