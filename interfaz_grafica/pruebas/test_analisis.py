"""Pruebas de la pestaña Análisis y de las posiciones de prueba de la demostración.

Primero se prueba el motor con las posiciones (no hace falta PySide6): cada nivel elige la
jugada esperada y la explicación muestra lo que pide la sección X del enunciado. Después se
maneja la ventana: cargar una posición de prueba o un FEN, analizarla sin jugar y comprobar
que la ventana sigue respondiendo mientras el Avanzado calcula.

Ejecutar desde la raíz del repositorio:
    QT_QPA_PLATFORM=offscreen python -m unittest discover -s interfaz_grafica/pruebas -v
"""
import os
import sys
import time
import unittest

CARPETA_INTERFAZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, CARPETA_INTERFAZ)
os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")

try:
    from PySide6.QtCore import QCoreApplication, QTimer
    from PySide6.QtWidgets import QApplication
except ImportError:  # sin PySide6 solo se prueba el motor
    QApplication = None

import conexion_motor as motor  # noqa: E402
from interfaz.posiciones_prueba import POSICIONES  # noqa: E402  (no importa PySide6)

SIN_MOTOR = "Hace falta el módulo 'ajedrez' (python -m pip install .)"
NIVEL = {1: "Básico", 2: "Medio", 3: "Avanzado"}


def prueba(nombre):
    return next(p for p in POSICIONES if p.nombre.startswith(nombre))


def esperar(condicion, segundos=20.0):
    """Atiende los eventos de Qt (como la ventana real) hasta que se cumpla la condición."""
    limite = time.monotonic() + segundos
    while time.monotonic() < limite:
        QCoreApplication.processEvents()
        if condicion():
            return True
        time.sleep(0.005)
    return False


@unittest.skipIf(motor.ajedrez is None, SIN_MOTOR)
class PosicionesDePrueba(unittest.TestCase):
    def test_cada_nivel_elige_la_jugada_esperada(self):
        for p in POSICIONES:
            motor.validar(p.fen)
            self.assertIn(p.nivel, p.esperadas, p.nombre)
            for nivel, jugada in p.esperadas.items():
                with self.subTest(posicion=p.nombre, nivel=NIVEL[nivel]):
                    a = motor.analizar(p.fen, nivel, [p.fen])
                    self.assertEqual(a.san, jugada)
                    self.assertEqual(a.profundidad, nivel)
                    self.assertEqual(len(a.alternativas), len(motor._posicion(p.fen).jugadas_legales()))

    def test_basico_explica_el_cambio_de_material_frente_a_otra_captura(self):
        a = motor.analizar(prueba("Básico: dama desprotegida en la apertura").fen, 1, None)
        self.assertEqual(a.san, "Cxd5")
        self.assertIn("gana +900 cp", a.por_que)
        self.assertIn("gana +320 cp", a.por_que)          # la otra captura (el caballo de e5)
        self.assertIn("balance inmediato +900", a.alternativas[0].detalle)
        self.assertEqual(a.defensas, [])                    # una semijugada: no mira al rival

    def test_medio_muestra_el_intercambio_y_la_alternativa_preferida(self):
        fen = prueba("Medio: torre defendida").fen
        self.assertEqual(motor.analizar(fen, 1, None).san, "Dxd8+")   # el Básico cae
        a = motor.analizar(fen, 2, None)
        self.assertEqual(a.san, "Dxg5")
        torre = next(v for v in a.alternativas if v.jugada == "Dxd8+")
        self.assertEqual(torre.linea, "Dxd8+ Axd8")                    # el intercambio
        self.assertIn("balance inmediato +500", torre.detalle)
        self.assertIn("Se descartó Dxd8+", a.por_que)
        self.assertIn("-400 cp", a.por_que)
        # Todas las respuestas del rival a Dxg5; la primera es la que el motor espera.
        self.assertEqual(len(a.defensas), len(motor._posicion(motor.mover(fen, "d2g5")).jugadas_legales()))
        self.assertEqual(a.defensas[0].valor, a.valor)

    def test_avanzado_explica_primera_jugada_defensas_y_mate(self):
        a = motor.analizar(prueba("Avanzado: mate en dos con jugada tranquila").fen, 3, None)
        self.assertEqual((a.san, a.valor), ("Te7", "mate en 2"))
        self.assertEqual(len(a.defensas), 17)
        replicas = {}
        for d in a.defensas:
            jugada, defensa, replica = d.linea.split()
            self.assertEqual((jugada, defensa), ("Te7", d.jugada))
            self.assertTrue(replica.endswith("#"), d.linea)
            self.assertEqual(d.valor, "mate en 2")
            replicas[defensa] = replica
        self.assertEqual(replicas["c6"], "Dh8#")                # si tapan c7, el mate es otro
        self.assertIn(replicas["Rb8"], ("Dh8#", "Te8#"))
        self.assertIn("todas terminan en mate", a.por_que)

    def test_avanzado_identifica_la_combinacion(self):
        a = motor.analizar(prueba("Avanzado: mate en dos con entrega").fen, 3, None)
        self.assertEqual(a.alternativas[0].linea, "Te8+ Txe8 Txe8#")
        self.assertIn("combinación (entrega 500 cp)", a.alternativas[0].detalle)
        self.assertIn("combinación", a.por_que)
        self.assertNotEqual(motor.analizar(prueba("Avanzado: mate en dos con entrega").fen, 2, None).valor,
                            "mate en 2")                       # el Medio no llega a verlo

    def test_ultimo_analisis_conserva_el_texto(self):
        motor.analizar(prueba("Básico: dama desprotegida (sencilla)").fen, 1, None)
        texto = motor.ultimo_analisis()
        self.assertIn("Elegida: Cxd5", texto)
        self.assertIn("Por qué:", texto)


@unittest.skipIf(QApplication is None or motor.ajedrez is None, "Hace falta PySide6 y " + SIN_MOTOR)
class PestanaAnalisis(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from interfaz import tema
        cls.app = QApplication.instance() or QApplication([])
        tema.aplicar(cls.app)

    def setUp(self):
        from interfaz.partida import Partida
        from interfaz.ventana import Ventana
        self.p = Partida()
        self.v = Ventana(self.p)
        self.v.resize(1500, 900)

    def tearDown(self):
        self.p.detener()
        self.v.close()

    def cargar(self, indice_prueba):
        """Lo que hace la persona: elegir la posición de la lista, confirmarla y pasar al Asistente."""
        self.v._elegir_prueba(indice_prueba + 1)
        self.v._confirmar()
        self.p.cambiar_modo("asistente")

    def analizar(self, nivel):
        self.v.analisis.nivel.poner(nivel)
        self.v.analisis.analizar_posicion()
        self.assertTrue(esperar(lambda: not self.v.analisis.calculando), "el análisis no terminó")
        return self.v.analisis.analisis

    def test_cargar_posicion_de_prueba_desde_asignacion(self):
        i = POSICIONES.index(prueba("Medio: torre defendida"))
        self.v._elegir_prueba(i + 1)
        self.assertEqual(self.v.campo_fen.text(), POSICIONES[i].fen)
        self.assertEqual(self.v.analisis.nivel.valor(), 2)            # queda elegido su nivel
        self.assertEqual(self.v.borrador["d8"], "r")
        self.v._confirmar()
        self.assertEqual(self.p.base, POSICIONES[i].fen)

    def test_cargar_fen_escrito_con_al_paso(self):
        fen = "4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 2"
        self.v.campo_fen.setText(fen)
        self.v._cargar_fen()
        self.assertEqual(self.v.al_paso.text(), "d6")
        self.v._confirmar()
        self.assertEqual(self.p.base.split()[3], "d6")

    def test_fen_mal_escrito_avisa_y_no_cambia_el_tablero(self):
        antes = dict(self.v.borrador)
        self.v.campo_fen.setText("esto no es un FEN")
        self.v._cargar_fen()
        self.assertEqual(self.v.borrador, antes)
        self.assertIn("no es una posición FEN", self.v.detalle.text())

    def test_comparar_niveles_en_la_misma_posicion_sin_jugar(self):
        self.cargar(POSICIONES.index(prueba("Medio: torre defendida")))
        self.assertEqual(self.analizar(1).san, "Dxd8+")
        a = self.analizar(2)
        self.assertEqual(a.san, "Dxg5")
        self.assertEqual(self.p.jugadas, [])                           # analizar no juega
        html = self.v.analisis.vista.toHtml()
        self.assertIn("Elegida: Dxg5", html)
        self.assertIn("Se descartó Dxd8+", html)
        self.assertIn("Dxd8+ Axd8", html)

    def test_defensas_del_mate_en_dos_en_la_pestana(self):
        self.cargar(POSICIONES.index(prueba("Avanzado: mate en dos con jugada tranquila")))
        self.analizar(3)
        html = self.v.analisis.vista.toHtml()
        self.assertIn("Defensas del rival a Te7 (17)", html)
        self.assertIn("Dh8#", html)
        self.assertIn("Posición de prueba.", html)                     # el guion para explicarla
        self.v.analisis.ver_en_grande()
        self.assertIn("Alternativas analizadas (45)", self.v.analisis._dialogo.findChild(
            type(self.v.analisis.vista)).toHtml())

    def test_se_llena_cuando_juega_el_sistema(self):
        self.p.cambiar_modo("juego")
        self.p.nivel_rival = 2
        self.p.iniciar()
        self.assertTrue(self.p.jugar("e2e4"))
        self.assertTrue(esperar(lambda: len(self.p.jugadas) == 2), "el sistema no respondió")
        a = self.v.analisis.analisis
        self.assertIsNotNone(a)
        self.assertEqual(a.nombre_nivel, "Medio")
        self.assertEqual(a.jugada, self.p.jugadas[1])
        self.assertIn(f"explica la jugada {a.san}, ya jugada", self.v.analisis.aviso.text())

    def test_la_ventana_responde_mientras_analiza_el_avanzado(self):
        # Medio juego donde el Avanzado tarda; un temporizador de Qt cuenta las vueltas del
        # ciclo de eventos mientras el motor calcula en otro hilo.
        self.v.campo_fen.setText("r1bq1rk1/pp2bppp/2n1pn2/2pp4/3P4/2PBPN2/PP1N1PPP/R2QK2R w KQ - 0 1")
        self.v._cargar_fen()
        self.v._confirmar()
        self.p.cambiar_modo("asistente")
        ticks = []
        reloj = QTimer()
        reloj.timeout.connect(lambda: ticks.append(time.monotonic()))
        reloj.start(10)
        self.v.analisis.nivel.poner(3)
        self.v.analisis.analizar_posicion()
        self.assertTrue(self.v.analisis.calculando)
        self.assertFalse(self.v.analisis.b_analizar.isEnabled())
        self.assertTrue(self.p.jugar("a2a4"))                          # se puede seguir jugando
        self.assertTrue(esperar(lambda: not self.v.analisis.calculando))
        reloj.stop()
        self.assertGreater(len(ticks), 5)
        self.assertEqual(self.v.analisis.analisis.profundidad, 3)
        self.assertIn("otra posición", self.v.analisis.aviso.text())   # ya se jugó a4


if __name__ == "__main__":
    unittest.main()
