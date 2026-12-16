# Herramienta de consola para probar el motor sin interfaz gráfica.
add_executable(ajedrez_cli ajedrez_cli.cpp)
target_link_libraries(ajedrez_cli PRIVATE ajedrez_motor)
