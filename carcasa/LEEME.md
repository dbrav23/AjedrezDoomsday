# Carcasa del ajedrez

Interfaz lista para conectarle un motor. No trae reglas ni inteligencia: las
piezas se mueven a cualquier casilla hasta que se programe `motor.py`.

## Ejecutar

    python -m pip install -r requirements.txt
    python main.py

## Conectar el motor

Solo hay que llenar las cinco funciones de `motor.py`:

| Función | Recibe | Devuelve |
|---|---|---|
| `destinos(fen, casilla)` | posición y "e2" | `{"e4": "mover", "d5": "capturar", "f3": "invalido"}` |
| `mover(fen, jugada)` | posición y "e2e4" | el FEN nuevo, o `raise ValueError("motivo")` |
| `jaque(fen)` | posición | "e1" o `None` |
| `resultado(historial)` | lista de FEN | "Jaque mate. Ganan las blancas." o `None` |
| `elegir(fen, nivel)` | posición y 1, 2 o 3 | "e7e5" |

Se pueden programar de una en una; la ventana sigue funcionando con las que falten.
Si el motor da un error, aparece escrito arriba del tablero.

El motor puede estar en otros archivos o en C++, siempre que `motor.py` lo llame.
