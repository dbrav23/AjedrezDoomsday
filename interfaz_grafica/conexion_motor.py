"""Conexión con el motor: une la interfaz con el motor en C++ (módulo `ajedrez`).

La interfaz llama a estas funciones. Las posiciones se pasan en FEN y las jugadas como
"e2e4" (con promoción: "e7e8q", usando q, r, b o n). Ninguna regla se programa aquí:
todo se le pregunta al motor en C++ (carpeta motor/ del repositorio).

Instalar el motor (una vez), desde la raíz del repositorio:
    python -m pip install .
"""
import os
import sys

try:
    import ajedrez
except ImportError:
    # Si se compiló con CMake (cmake -S . -B build -DAJEDREZ_PYTHON=ON) en vez de pip, el
    # módulo queda en build/enlace_python (o build/enlace_python/Release en Windows con Visual Studio).
    _raiz = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    for _carpeta in ("build/enlace_python", "build/enlace_python/Release", "build/enlace_python/Debug"):
        sys.path.append(os.path.join(_raiz, _carpeta))
    try:
        import ajedrez
    except ImportError:
        ajedrez = None

FALTA_MOTOR = ("No se encontró el motor en C++ (módulo 'ajedrez'). Instalalo desde la raíz del "
               "repositorio con: python -m pip install .")

# Señal adicional de las jugadas especiales (la interfaz la escribe en la casilla).
_ETIQUETA = {"ENROQUE_CORTO": "Enroque", "ENROQUE_LARGO": "Enroque", "AL_PASO": "Al paso",
             "PROMOCION": "Corona"}
_COLOR = {"INVALIDO": "invalido", "MOVIMIENTO": "mover", "CAPTURA": "capturar"}

# Último historial recibido en resultado(): elegir() lo usa para ver la triple repetición
# dentro de sus variantes (la interfaz solo le pasa la posición actual).
_historial = []
# Último análisis del sistema, para mostrar las variantes (ver ultimo_analisis()).
_analisis = None


def _motor():
    if ajedrez is None:
        raise RuntimeError(FALTA_MOTOR)
    return ajedrez


def _posicion(fen):
    try:
        return _motor().Posicion.desde_fen(fen)
    except ValueError as e:
        raise ValueError(f"Posición inválida: {e}") from None


# ------------------------------------------------------------------ funciones de la interfaz
def destinos(fen, casilla):
    """Adónde puede ir la pieza de `casilla`: {"e4": "mover", "d5": "capturar", "f3": "invalido"}.

    Se marcan las jugadas legales y, en rojo, los destinos que la pieza "alcanzaría" pero no
    valen (pieza propia, camino bloqueado, rey en jaque, enroque prohibido).
    """
    marcas = {}
    for destino, c in _motor().destinos_para_marcar(_posicion(fen), casilla).items():
        tipo = _COLOR[c.tipo.name]
        etiqueta = _ETIQUETA.get(c.especial.name)
        marcas[destino] = f"{tipo} {etiqueta}" if etiqueta and tipo != "invalido" else tipo
    return marcas


def mover(fen, jugada):
    """Devuelve el FEN después de la jugada, o raise ValueError("motivo") si no vale."""
    pos = _posicion(fen)
    m = _motor().leer_jugada(pos, jugada)
    if m is None:
        raise ValueError(_motivo(pos, jugada))
    return pos.aplicar(m).fen()


def jaque(fen):
    """Casilla del rey en jaque ("e1"), o None si no hay jaque."""
    pos = _posicion(fen)
    return pos.rey(pos.turno) if pos.en_jaque() else None


def resultado(historial):
    """Texto final ("Jaque mate. Ganan las blancas.") o None si la partida sigue.

    `historial` es la lista de todos los FEN de la partida, del primero al actual.
    """
    global _historial
    _historial = list(historial)
    posiciones = [_posicion(f) for f in historial]
    actual = posiciones[-1]
    if not actual.jugadas_legales():
        if actual.en_jaque():
            ganan = "negras" if actual.turno == _motor().Color.BLANCO else "blancas"
            return f"Jaque mate. Ganan las {ganan}."
        return "Tablas por ahogado."
    clave = ajedrez.clave_repeticion(actual)
    if sum(ajedrez.clave_repeticion(p) == clave for p in posiciones) >= 3:
        return "Tablas por triple repetición."
    return None


def elegir(fen, nivel):
    """Jugada del sistema ("e7e5"). `nivel`: 1 Básico, 2 Medio, 3 Avanzado.

    Corre en un hilo aparte. El cálculo en C++ suelta el GIL, así la ventana sigue respondiendo.
    """
    global _analisis
    pos = _posicion(fen)
    previas = _historial if _historial and _historial[-1] == fen else [fen]
    r = _motor().buscar(pos, ajedrez.Nivel(int(nivel)), [_posicion(f) for f in previas])
    _analisis = r
    return r.mejor.texto() if r.hay_jugada else None


# ------------------------------------------------------------- funciones opcionales extra
def traducir(fen, texto):
    """Convierte lo que escribe el usuario ("Cf3", "O-O", "exd5", "e8=D") a "g1f3".

    Si ya viene como "e2e4" se devuelve igual, para que mover() explique el error si no vale.
    """
    texto = texto.strip()
    if len(texto) in (4, 5) and texto[:4].lower() == texto[:4] and texto[0] in "abcdefgh" \
            and texto[2] in "abcdefgh" and texto[1] in "12345678" and texto[3] in "12345678":
        return texto.lower()
    m = _motor().leer_jugada(_posicion(fen), texto)
    if m is None:
        raise ValueError(f"No entendí «{texto}» o no es legal. Escribila así: e2e4, Cf3, exd5 u O-O.")
    return m.texto()


def validar(fen):
    """Revisa una posición personalizada antes de confirmarla. raise ValueError("motivo")."""
    if ajedrez is not None:  # sin el motor no hay con qué revisar: se acepta tal cual
        _posicion(fen)


def ultimo_analisis(max_alternativas=8):
    """Texto con las variantes que analizó el sistema en su última jugada (pestaña Análisis)."""
    if _analisis is None:
        return "Todavía no hay análisis."
    return _analisis.explicacion(max_alternativas)


def _motivo(pos, jugada):
    """Explicación para una jugada que no vale."""
    if len(jugada) < 4:
        return "Escribí la jugada así: e2e4, Cf3 u O-O."
    try:
        c = ajedrez.clasificar_destino(pos, jugada[:2], jugada[2:4])
    except ValueError:
        return f"No entendí «{jugada}». Escribila así: e2e4, Cf3 u O-O."
    if c.tipo != ajedrez.TipoDestino.INVALIDO:
        return "Para coronar hay que elegir la pieza: dama, torre, alfil o caballo."
    return c.motivo
