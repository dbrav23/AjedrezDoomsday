"""Convierte entre texto FEN y un diccionario como {"e1": "K", "e8": "k"}."""

INICIAL = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"


def leer(fen):
    """Devuelve (piezas, turno). Mayúsculas: blancas. Turno: "w" o "b"."""
    partes = fen.split()
    filas = partes[0].split("/") if partes else []
    if len(filas) != 8 or len(partes) < 2 or partes[1] not in ("w", "b"):
        raise ValueError("Ese texto no es una posición FEN.")
    piezas = {}
    for i, fila in enumerate(filas):
        col = 0
        for c in fila:
            if c.isdigit():
                col += int(c)
            elif c in "PNBRQKpnbrqk" and col < 8:
                piezas["abcdefgh"[col] + str(8 - i)] = c
                col += 1
            else:
                raise ValueError("Ese texto no es una posición FEN.")
        if col != 8:
            raise ValueError("Ese texto no es una posición FEN.")
    return piezas, partes[1]


def escribir(piezas, turno, enroque="-", al_paso="-"):
    filas = []
    for fila in "87654321":
        texto, vacias = "", 0
        for col in "abcdefgh":
            p = piezas.get(col + fila)
            if p is None:
                vacias += 1
                continue
            texto += (str(vacias) if vacias else "") + p
            vacias = 0
        filas.append(texto + (str(vacias) if vacias else ""))
    return f"{'/'.join(filas)} {turno} {enroque or '-'} {al_paso or '-'} 0 1"
