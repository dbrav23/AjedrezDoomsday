"""Aquí va el motor de ajedrez. Es el único archivo que hay que cambiar.

La interfaz llama a estas cinco funciones. Las posiciones se pasan en FEN y
las jugadas como "e2e4" (con promoción: "e7e8q", usando q, r, b o n).
"""
from interfaz import posicion


def destinos(fen, casilla):
    """Adónde puede ir la pieza de `casilla`. Pinta el tablero de colores.

    Ejemplo: {"e4": "mover", "d5": "capturar", "f3": "invalido"}
    Se puede agregar una etiqueta: {"g1": "mover Enroque"}
    """
    return {}


def mover(fen, jugada):
    """Devuelve el FEN después de la jugada.

    Si la jugada no vale: raise ValueError("motivo para mostrar en pantalla")
    """
    # Provisional: mueve la pieza sin revisar ninguna regla.
    piezas, turno = posicion.leer(fen)
    pieza = piezas.pop(jugada[:2])
    if len(jugada) == 5:
        pieza = jugada[4].upper() if turno == "w" else jugada[4]
    piezas[jugada[2:4]] = pieza
    return posicion.escribir(piezas, "b" if turno == "w" else "w")


def jaque(fen):
    """Casilla del rey en jaque ("e1"), o None si no hay jaque."""
    return None


def resultado(historial):
    """Texto final ("Jaque mate. Ganan las blancas.") o None si la partida sigue.

    `historial` es la lista de todos los FEN de la partida, del primero al actual.
    Sirve para detectar la triple repetición.
    """
    return None


def elegir(fen, nivel):
    """Jugada del sistema. `nivel`: 1 Básico, 2 Medio, 3 Avanzado.

    Corre en un hilo aparte: puede tardar sin congelar la ventana.
    """
    return None
