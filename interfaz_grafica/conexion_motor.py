"""Conexión con el motor: une la interfaz con el motor en C++ (módulo `ajedrez`).

La interfaz llama a estas funciones. Las posiciones se pasan en FEN y las jugadas como
"e2e4" (con promoción: "e7e8q", usando q, r, b o n). Ninguna regla se programa aquí:
todo se le pregunta al motor en C++ (carpeta motor/ del repositorio).

Instalar el motor (una vez), desde la raíz del repositorio:
    python -m pip install .
"""
from __future__ import annotations

import os
import sys
from dataclasses import dataclass, field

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
               "repositorio con ./instalar.sh (Windows: instalar.bat).")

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
    return analizar(fen, nivel).jugada


# ------------------------------------------------------------------ pestaña Análisis
@dataclass
class Variante:
    """Una línea analizada, lista para mostrar en la pestaña Análisis."""
    jugada: str          # la jugada que se compara, en notación algebraica ("Cxd5", o la defensa "Txe8")
    valor: str           # "+720 cp", "mate en 2" (siempre para el bando que decide)
    cp: int              # el mismo valor como número (centipeones; un mate vale cerca de 100000)
    linea: str           # línea esperada completa: "Te8+ Txe8 Txe8#"
    detalle: str         # desglose de la evaluación al final de la línea y notas


@dataclass
class Analisis:
    """Lo que analizó el motor para decidir una jugada, sin objetos de C++ (se puede guardar)."""
    fen: str
    nivel: int           # 1 Básico, 2 Medio, 3 Avanzado
    nombre_nivel: str
    bando: str           # "blancas" o "negras": quién decide
    profundidad: int     # semijugadas completas
    posiciones: int      # posiciones visitadas por la búsqueda
    segundos: float
    cancelado: bool
    jugada: str | None   # "e2e4", lo que se juega; None si no hay jugadas legales
    san: str             # la misma jugada en notación algebraica: "e4"
    valor: str
    por_que: str         # explicación breve de la elección
    texto: str           # explicación completa (la misma que da ajedrez_cli analizar)
    alternativas: list = field(default_factory=list)  # [Variante], de mejor a peor
    defensas: list = field(default_factory=list)      # [Variante]: respuestas del rival a la elegida


def _detalle(v):
    notas = [v.hoja.texto()]
    if v.balance_inmediato:
        notas.append(f"balance inmediato {v.balance_inmediato:+d}")
    if v.final:
        notas.append(f"termina en {v.final}")
    if v.combinacion:
        notas.append(f"combinación (entrega {-v.entrega} cp)")
    return " | ".join(notas)


def _variante(v, desde=0):
    return Variante(v.linea_san[desde], ajedrez.texto_valor(v.valor), v.valor, " ".join(v.linea_san), _detalle(v))


def analizar(fen, nivel, historial=None):
    """Busca la jugada del `nivel` en `fen` y devuelve un Analisis con las variantes.

    `historial`: FEN de la partida hasta `fen` (para ver la triple repetición dentro de las
    variantes). Si no se da, se usa el último que recibió resultado(). No juega nada.
    Llamarla desde un hilo aparte: el cálculo en C++ suelta el GIL.
    """
    global _analisis
    pos = _posicion(fen)
    if historial is None:
        historial = _historial
    previas = list(historial) if historial and historial[-1] == fen else [fen]
    r = _motor().buscar(pos, ajedrez.Nivel(int(nivel)), [_posicion(f) for f in previas])
    _analisis = r
    return Analisis(
        fen=fen, nivel=int(nivel), nombre_nivel=ajedrez.nombre_nivel(r.nivel),
        bando="blancas" if r.bando == ajedrez.Color.BLANCO else "negras",
        profundidad=r.profundidad, posiciones=r.nodos, segundos=r.segundos, cancelado=r.cancelada,
        jugada=r.mejor.texto() if r.hay_jugada else None, san=r.mejor_san,
        valor=ajedrez.texto_valor(r.valor) if r.hay_jugada else "",
        por_que=r.por_que(), texto=r.explicacion(),
        alternativas=[_variante(v) for v in r.alternativas],
        defensas=[_variante(v, 1) for v in r.defensas])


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
