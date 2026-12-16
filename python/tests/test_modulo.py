"""Pruebas del módulo de Python `ajedrez` (enlace al motor C++).

Comprueban que la interfaz en Python ve las mismas reglas que las pruebas de C++.
Se ejecutan con ctest, o a mano:
    PYTHONPATH=build/python python3 -m unittest discover -s python/tests -v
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


if __name__ == "__main__":
    unittest.main()
