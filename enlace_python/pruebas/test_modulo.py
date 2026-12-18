"""Pruebas del módulo de Python `ajedrez` (enlace al motor C++).

Comprueban que la interfaz en Python ve las mismas reglas que las pruebas de C++.
Se ejecutan con ctest, o a mano:
    PYTHONPATH=build/enlace_python python3 -m unittest discover -s enlace_python/pruebas -v
"""
import threading
import unittest

import ajedrez


class PruebasModulo(unittest.TestCase):
    def test_posicion_inicial(self):
        p = ajedrez.Posicion.inicial()
        self.assertEqual(p.fen(), "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1")
        self.assertEqual(p.turno, ajedrez.Color.BLANCO)
        self.assertEqual(p.en("e1").tipo, ajedrez.TipoPieza.REY)
        self.assertEqual(len(p.jugadas_legales()), 20)

    def test_fen_invalido_lanza_value_error_con_motivo(self):
        with self.assertRaises(ValueError) as ctx:
            ajedrez.Posicion.desde_fen("4k3/8/8/8/8/8/8/8 w - - 0 1")  # falta el rey blanco
        self.assertIn("rey", str(ctx.exception))

    def test_mate_del_loco(self):
        partida = ajedrez.Partida()
        for jugada in ["f2f3", "e7e5", "g2g4", "d8h4"]:
            self.assertIsNotNone(partida.jugar(jugada))
        self.assertEqual(partida.estado, ajedrez.EstadoPartida.JAQUE_MATE)
        self.assertEqual(partida.ganador, ajedrez.Color.NEGRO)
        self.assertTrue(partida.terminada())

    def test_jugada_ilegal_devuelve_none(self):
        partida = ajedrez.Partida()
        self.assertIsNone(partida.jugar("e2", "e5"))
        self.assertEqual(len(partida.jugadas), 0)

    def test_promocion_con_pieza_elegida(self):
        partida = ajedrez.Partida(ajedrez.Posicion.desde_fen("8/4P3/8/8/8/8/k7/4K3 w - - 0 1"))
        self.assertIsNone(partida.jugar("e7", "e8"))  # falta elegir la pieza
        m = partida.jugar("e7", "e8", ajedrez.TipoPieza.CABALLO)
        self.assertEqual(m.texto(), "e7e8n")

    def test_asistente_colores(self):
        p = ajedrez.Posicion.desde_fen("4k3/4r3/8/8/8/8/4B3/4K3 w - - 0 1")
        destino = ajedrez.clasificar_destino(p, "e2", "d3")
        self.assertEqual(destino.tipo, ajedrez.TipoDestino.INVALIDO)
        self.assertIn("clavada", destino.motivo)

        destinos = ajedrez.clasificar_destinos(ajedrez.Posicion.inicial(), "g1")
        legales = [c for c, d in destinos.items() if d.tipo != ajedrez.TipoDestino.INVALIDO]
        self.assertEqual(sorted(legales), ["f3", "h3"])

    def test_casilla_invalida_lanza_value_error(self):
        with self.assertRaises(ValueError):
            ajedrez.Posicion.inicial().en("z9")

    def test_perft_libera_el_gil(self):
        # Mientras perft calcula en C++, otro hilo de Python sigue avanzando: es lo mismo que
        # necesitará la interfaz cuando el motor calcule una jugada del nivel Avanzado.
        resultado = {}
        hilo = threading.Thread(
            target=lambda: resultado.setdefault("n", ajedrez.perft(ajedrez.Posicion.inicial(), 5)))
        vueltas = 0
        hilo.start()
        while hilo.is_alive():
            vueltas += 1
            hilo.join(timeout=0.001)
        self.assertEqual(resultado["n"], 4865609)
        self.assertGreater(vueltas, 10)


class PruebasNotacion(unittest.TestCase):
    def test_jugar_en_notacion_algebraica(self):
        partida = ajedrez.Partida()
        for jugada in ["e4", "e5", "Cf3", "Cc6", "Ab5", "a6", "O-O"]:
            self.assertIsNotNone(partida.jugar(jugada), jugada)
        self.assertEqual(partida.jugadas_san, ["e4", "e5", "Cf3", "Cc6", "Ab5", "a6", "O-O"])

    def test_a_san_y_leer_jugada(self):
        p = ajedrez.Posicion.inicial()
        m = ajedrez.leer_jugada(p, "Cf3")
        self.assertEqual(m.texto(), "g1f3")
        self.assertEqual(ajedrez.a_san(p, m), "Cf3")
        self.assertIsNone(ajedrez.leer_jugada(p, "Cf4"))

    def test_rey_para_pintar_jaque(self):
        p = ajedrez.Posicion.inicial()
        self.assertEqual(p.rey(ajedrez.Color.NEGRO), "e8")


class PruebasNiveles(unittest.TestCase):
    def test_basico_captura_la_dama(self):
        partida = ajedrez.Partida(ajedrez.Posicion.desde_fen("4k3/p7/8/3q4/8/4N3/8/R3K3 w - - 0 1"))
        r = ajedrez.buscar(partida, ajedrez.Nivel.BASICO)
        self.assertEqual(r.mejor_san, "Cxd5")
        self.assertEqual(r.profundidad, 1)
        self.assertEqual(r.alternativas[0].balance_inmediato, 900)
        self.assertIn("Elegida: Cxd5", r.explicacion())

    def test_avanzado_mate_en_dos(self):
        partida = ajedrez.Partida(ajedrez.Posicion.desde_fen("r5k1/5ppp/8/8/8/8/4RPPP/4R1K1 w - - 0 1"))
        r = ajedrez.buscar(partida, ajedrez.Nivel.AVANZADO)
        self.assertEqual(r.mejor_san, "Te8+")
        self.assertEqual(ajedrez.jugadas_hasta_mate(r.valor), 2)
        mejor = r.alternativas[0]
        self.assertEqual(mejor.linea_san, ["Te8+", "Txe8", "Txe8#"])
        self.assertEqual(mejor.final, "mate")
        self.assertTrue(mejor.combinacion)

    def test_defensas_y_por_que_del_mate_en_dos(self):
        # 1.Te7 (sin jaque) amenaza Dxc7#: las 17 respuestas de las negras reciben mate.
        pos = ajedrez.Posicion.desde_fen("2k5/ppp5/1r6/4R3/8/2Q5/PPP2B2/2K5 w - - 0 1")
        r = ajedrez.buscar(pos, ajedrez.Nivel.AVANZADO)
        self.assertEqual(r.mejor_san, "Te7")
        self.assertEqual(ajedrez.texto_valor(r.valor), "mate en 2")
        self.assertEqual(len(r.defensas), len(pos.aplicar(r.mejor).jugadas_legales()))
        for d in r.defensas:
            self.assertEqual(d.linea_san[0], "Te7")
            self.assertTrue(d.linea_san[-1].endswith("#"))
            self.assertEqual(d.final, "mate")
        self.assertIn("todas terminan en mate", r.por_que())
        self.assertIn("Defensas del rival a Te7", r.explicacion())
        self.assertEqual(r.alternativas[0].entrega, 0)   # no entrega material: no es combinación

    def test_basico_no_tiene_defensas(self):
        r = ajedrez.buscar(ajedrez.Partida(), ajedrez.Nivel.BASICO)
        self.assertEqual(len(r.defensas), 0)
        self.assertIn("Con una semijugada", r.por_que())

    def test_pausar_desde_la_interfaz(self):
        # Lo que hará el botón Pausar: activar la bandera mientras el motor calcula en otro hilo.
        partida = ajedrez.Partida()
        detener = ajedrez.Detener()
        resultado = {}
        hilo = threading.Thread(target=lambda: resultado.setdefault(
            "r", ajedrez.buscar(partida, ajedrez.Nivel.AVANZADO, detener, profundidad_maxima=30)))
        hilo.start()
        hilo.join(timeout=0.1)          # la interfaz sigue funcionando mientras tanto
        detener.activar()
        hilo.join(timeout=5)
        self.assertFalse(hilo.is_alive())
        self.assertTrue(resultado["r"].cancelada)
        self.assertEqual(len(partida.jugadas), 0)  # la partida no cambió


class PruebasParaLaInterfaz(unittest.TestCase):
    """Funciones que usa interfaz_grafica/conexion_motor.py (la interfaz trabaja con FEN)."""

    def test_aplicar_desde_fen(self):
        p = ajedrez.Posicion.desde_fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1")
        m = ajedrez.leer_jugada(p, "O-O")
        self.assertEqual(p.aplicar(m).fen(), "r3k2r/8/8/8/8/8/8/R4RK1 b kq - 1 1")

    def test_destinos_para_marcar(self):
        p = ajedrez.Posicion.inicial()
        marcas = ajedrez.destinos_para_marcar(p, "e1")
        # Vecinas del rey y casillas de enroque (c1, g1): todas ocupadas por piezas propias.
        self.assertEqual(sorted(marcas), ["c1", "d1", "d2", "e2", "f1", "f2", "g1"])
        self.assertTrue(all(c.tipo == ajedrez.TipoDestino.INVALIDO for c in marcas.values()))
        self.assertEqual(ajedrez.destinos_para_marcar(p, "e7"), {})      # no es su turno

    def test_clave_repeticion_ignora_contadores(self):
        a = ajedrez.Posicion.desde_fen("4k3/8/8/8/8/8/8/4K3 w - - 0 1")
        b = ajedrez.Posicion.desde_fen("4k3/8/8/8/8/8/8/4K3 w - - 7 30")
        self.assertEqual(ajedrez.clave_repeticion(a), ajedrez.clave_repeticion(b))

    def test_buscar_desde_posicion_con_historial(self):
        # Las negras pueden repetir por tercera vez con Cg8: el motor debe verlo como tablas.
        partida = ajedrez.Partida()
        historial = [partida.posicion]
        for j in ["g1f3", "g8f6", "f3g1", "f6g8", "g1f3", "g8f6", "f3g1"]:
            partida.jugar(j)
            historial.append(partida.posicion)
        r = ajedrez.buscar(partida.posicion, ajedrez.Nivel.MEDIO, historial)
        repetir = [v for v in r.alternativas if v.jugada.texto() == "f6g8"][0]
        self.assertEqual(repetir.final, "triple repetición")
        self.assertEqual(repetir.valor, 0)


if __name__ == "__main__":
    unittest.main()
