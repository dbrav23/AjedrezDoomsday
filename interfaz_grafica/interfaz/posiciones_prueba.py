"""Posiciones de prueba para la demostración (sección X del enunciado, "Pruebas durante la
demostración"). Se cargan desde Asignación de tablero y se analizan en la pestaña Análisis.

El profesor traerá posiciones desconocidas; estas sirven para ensayar cómo se explica cada
nivel. Hay una versión sencilla y una "de partida" por nivel. Las mismas posiciones se
prueban en motor/pruebas/prueba_busqueda.cpp (C++) y en interfaz_grafica/pruebas.

Los mates en dos se comprobaron además por fuerza bruta con python-chess, como árbitro
externo (documentacion/motor/analisis_y_plan.md, sección 6.7).
"""
from dataclasses import dataclass


@dataclass(frozen=True)
class PosicionPrueba:
    nombre: str       # lo que se ve en la lista
    nivel: int        # nivel que demuestra: 1 Básico, 2 Medio, 3 Avanzado
    fen: str
    esperadas: dict   # jugada que elige cada nivel, en notación algebraica: {1: "Cxd5", ...}
    guion: str        # qué mostrar y explicar ante el profesor


POSICIONES = (
    PosicionPrueba(
        "Básico: dama desprotegida (sencilla)", 1,
        "4k3/p7/8/3q4/8/4N3/8/R3K3 w - - 0 1",
        {1: "Cxd5", 2: "Cxd5", 3: "Cxd5"},
        "Cxd5 gana la dama (+900 cp); la otra captura, Txa7, solo un peón (+100 cp)."),
    PosicionPrueba(
        "Básico: dama desprotegida en la apertura", 1,
        "r1b1kb1r/ppp2ppp/8/3qn3/3P4/2N2N2/PPP2PPP/R1BQKB1R w KQkq - 0 7",
        {1: "Cxd5", 2: "Cxd5", 3: "Cxd5"},
        "La dama de d5 no tiene defensa: Cxd5 gana +900 cp. La otra captura, dxe5 o Cxe5, "
        "gana un caballo (+320 cp). La diferencia de valor entre ambas es solo de material."),
    PosicionPrueba(
        "Medio: peón envenenado (sencilla)", 2,
        "4k3/2p5/3p4/8/8/8/8/3QK3 w - - 0 1",
        {1: "Dxd6", 2: "Dg4", 3: "Dg4"},
        "El Básico juega Dxd6 (+100 cp). El Medio ve la respuesta cxd6: el balance queda en "
        "-800 cp, así que prefiere una jugada que no pierde la dama."),
    PosicionPrueba(
        "Medio: torre defendida y alfil suelto", 2,
        "3r2k1/pp3ppp/2n5/6b1/8/2P2N1P/PP1Q1PP1/6K1 w - - 0 1",
        {1: "Dxd8+", 2: "Dxg5", 3: "Dxg5"},
        "El Básico juega Dxd8+ (+500 cp), pero Axd8 recupera la dama: -400 cp. Cxg5 gana el "
        "alfil y deja la dama a merced de Txd2. El Medio prefiere Dxg5: gana el alfil (+330 cp) "
        "y saca la dama del ataque."),
    PosicionPrueba(
        "Avanzado: mate en dos con entrega de torre", 3,
        "r5k1/5ppp/8/8/8/8/4RPPP/4R1K1 w - - 0 1",
        {3: "Te8+"},
        "1.Te8+ Txe8 (única defensa) 2.Txe8#. Combinación: entrega una torre y da mate. "
        "El Medio, con dos semijugadas, no llega a ver el mate."),
    PosicionPrueba(
        "Avanzado: mate en dos con jugada tranquila", 3,
        "2k5/ppp5/1r6/4R3/8/2Q5/PPP2B2/2K5 w - - 0 1",
        {1: "Axb6", 2: "Axb6", 3: "Te7"},
        "1.Te7 no da jaque, pero amenaza Dxc7#. Las 17 defensas pierden: casi todas con Dxc7#; "
        "si las negras cubren c7 (c6, c5, Tc6), Dh8#; si el rey va a b8, Dh8# o Te8#. "
        "El Básico y el Medio ganan la torre con Axb6 y no ven el mate."),
)
