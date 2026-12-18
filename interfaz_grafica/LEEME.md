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
| `ultimo_analisis()` | Texto con las variantes que analizó el sistema en su última jugada (para la pestaña Análisis; falta mostrarlo en la ventana) |

## Pruebas

    python -m unittest discover -s interfaz_grafica/pruebas

Manejan la ventana real (clics, cuadro de texto, botones) y revisan enroques, capturas, al
paso, coronación, clavadas, jaque, mate, ahogado, triple repetición, Saltar turno, Asignación,
Modo Juego y Modo Demo. En Linux sin pantalla: `QT_QPA_PLATFORM=offscreen`.
