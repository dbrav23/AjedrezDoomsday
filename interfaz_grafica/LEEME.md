# Interfaz gráfica del ajedrez

Interfaz gráfica del grupo (PySide6). Las reglas y las decisiones del sistema las pone el
motor en C++ de la carpeta `motor/`, a través de `conexion_motor.py`.

## Ejecutar

Desde la raíz del repositorio (una vez):

    python -m pip install .                         # compila e instala el motor (módulo "ajedrez")
    python -m pip install -r interfaz_grafica/requirements.txt

Y luego:

    python interfaz_grafica/main.py

`pip install .` necesita CMake y un compilador de C++: en Windows, "Build Tools for Visual
Studio" (carga de trabajo "Desarrollo para el escritorio con C++"); en Raspberry Pi OS,
`sudo apt install cmake g++ python3-dev`. Si falta el motor, la ventana abre igual y avisa
arriba del tablero cómo instalarlo.

## Funciones de `conexion_motor.py`

Las cinco que pide la interfaz ya llaman al motor:

| Función | Recibe | Devuelve |
|---|---|---|
| `destinos(fen, casilla)` | posición y "e2" | `{"e4": "mover", "d5": "capturar", "f3": "invalido"}` |
| `mover(fen, jugada)` | posición y "e2e4" | el FEN nuevo, o `raise ValueError("motivo")` |
| `jaque(fen)` | posición | "e1" o `None` |
| `resultado(historial)` | lista de FEN | "Jaque mate. Ganan las blancas." o `None` |
| `elegir(fen, nivel)` | posición y 1, 2 o 3 | "e7e5" |

Extras que la interfaz usa si existen:

| Función | Para qué |
|---|---|
| `traducir(fen, texto)` | Acepta "Cf3", "O-O", "exd5" (notación en español) además de "e2e4" |
| `validar(fen)` | Asignación de tablero: rechaza posiciones imposibles con el motivo |
| `analizar(fen, nivel, historial)` | Lo mismo que `elegir`, pero devuelve un `Analisis` con la jugada, el porqué, las alternativas y las defensas del rival (pestaña Análisis) |
| `ultimo_analisis()` | Texto con las variantes del último análisis (el mismo que da `ajedrez_cli analizar`) |

## Asignación de tablero: poner y quitar piezas

Se elige una pieza de la paleta y cada clic en el tablero la pone. Para quitar piezas una por
una está el **borrador** (la goma, a la derecha de la paleta): con el borrador elegido, cada clic
sobre una pieza la quita, y la pieza que se va a borrar se resalta en rojo al pasar el ratón.
El clic derecho sobre una pieza también la quita. En los dos casos el clic cuenta solo dentro de
la zona de la pieza: un cuadrado centrado en la casilla, de 75 % de su lado (`ZONA_PIEZA` en
`interfaz/tablero.py`); un clic en el borde de la casilla no borra nada. Elegir una pieza deja
el borrador, y elegir el borrador suelta la pieza.

## Pestaña Análisis y posiciones de prueba

A la derecha, debajo de los controles, hay dos pestañas: **Jugadas** y **Análisis**. La
pestaña Análisis muestra cómo decidió el motor: nivel, profundidad, posiciones analizadas,
jugada elegida y por qué, todas las alternativas con su valor y su línea esperada, y (desde el
Medio) todas las respuestas del rival a la jugada elegida con la réplica propia. Se llena sola
cada vez que juega el sistema. El botón **Analizar esta posición** analiza el tablero con el
nivel elegido sin jugar nada, en un hilo aparte (la ventana sigue respondiendo). **Ver en
grande** abre todo en una ventana aparte, para el proyector.

En **Asignación de tablero**, la lista "Posiciones de prueba…" trae seis posiciones para
ensayar las pruebas de la demostración (dos por nivel, en `interfaz/posiciones_prueba.py`), y
el cuadro de FEN acepta cualquier posición (por ejemplo, la que traiga el profesor). Después
de Cargar hay que presionar Confirmar posición. El guion de la demostración está en
`documentacion/motor/analisis_y_plan.md`, sección 6.7.

## Pruebas

    python -m unittest discover -s interfaz_grafica/pruebas

Manejan la ventana real (clics, cuadro de texto, botones) y revisan enroques, capturas, al
paso, coronación, clavadas, jaque, mate, ahogado, triple repetición, Saltar turno, Asignación
(con el borrador y la zona de 75 % para quitar piezas), Modo Juego y Modo Demo
(`test_interfaz.py`), y la pestaña Análisis con las posiciones de prueba (`test_analisis.py`). En Linux sin pantalla: `QT_QPA_PLATFORM=offscreen`.
