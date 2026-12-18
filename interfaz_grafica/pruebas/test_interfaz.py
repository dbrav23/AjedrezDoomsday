"""Pruebas de la interfaz con el motor conectado: se maneja la ventana real como lo haría
una persona (clics en casillas, jugadas escritas, botones) y se revisa lo que queda en el
tablero. No hace falta pantalla: corre con QT_QPA_PLATFORM=offscreen.

Ejecutar desde la raíz del repositorio (con el motor instalado: python -m pip install .):
    QT_QPA_PLATFORM=offscreen python -m unittest discover -s interfaz_grafica/pruebas -v
En Windows (PowerShell):  $env:QT_QPA_PLATFORM="offscreen"; python -m unittest discover -s interfaz_grafica/pruebas -v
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
except ImportError:  # sin PySide6 no se puede probar la ventana
    QApplication = None

import conexion_motor as motor  # noqa: E402  (puente entre la interfaz y el motor en C++)

NECESITA = "Hace falta PySide6 y el módulo 'ajedrez' (python -m pip install .)"


def esperar(condicion, segundos=20.0):
    """Atiende los eventos de Qt (como la ventana real) hasta que se cumpla la condición."""
    limite = time.monotonic() + segundos
    while time.monotonic() < limite:
        QCoreApplication.processEvents()
        if condicion():
            return True
        time.sleep(0.005)
    return False


@unittest.skipIf(QApplication is None or motor.ajedrez is None, NECESITA)
class PruebasInterfaz(unittest.TestCase):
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
        self.avisos = []
        self.p.aviso.connect(lambda texto, error: self.avisos.append((texto, error)))

    def tearDown(self):
        self.p.detener()
        self.v.close()

    # ------------------------------------------------------------------ ayudas
    def asistente_desde(self, fen):
        """Asignación de tablero con `fen` y paso al Modo Asistente."""
        self.p.asignar(fen)
        self.assertEqual(self.p.base, fen, self.avisos)
        self.p.cambiar_modo("asistente")

    def clic(self, *casillas):
        for c in casillas:
            self.p.tocar(c)

    def piezas(self):
        from interfaz import posicion
        return posicion.leer(self.p.fen)[0]

    def ultimo_error(self):
        errores = [t for t, e in self.avisos if e]
        return errores[-1] if errores else ""

    # ------------------------------------------------------------ Modo Asistente
    def test_colores_al_elegir_un_peon(self):
        self.p.cambiar_modo("asistente")
        self.clic("e2")
        self.assertEqual(self.p.marcas, {"e3": "mover", "e4": "mover"})

    def test_enroque_corto_y_largo_de_ambos_bandos(self):
        self.asistente_desde("r3k2r/pppppppp/8/8/8/8/PPPPPPPP/R3K2R w KQkq - 0 1")
        self.clic("e1")
        self.assertEqual(self.p.marcas.get("g1"), "mover Enroque")
        self.assertEqual(self.p.marcas.get("c1"), "mover Enroque")
        self.clic("g1")                                   # O-O de las blancas
        self.assertEqual(self.piezas().get("g1"), "K")
        self.assertEqual(self.piezas().get("f1"), "R")
        self.assertNotIn("h1", self.piezas())
        self.clic("e8", "c8")                             # O-O-O de las negras
        self.assertEqual(self.piezas().get("c8"), "k")
        self.assertEqual(self.piezas().get("d8"), "r")
        self.assertNotIn("a8", self.piezas())
        self.assertEqual(self.p.fen.split()[2], "-")      # ya nadie puede enrocar

    def test_enroque_por_casilla_atacada_se_rechaza_y_explica(self):
        self.asistente_desde("4kr2/8/8/8/8/8/8/R3K2R w KQ - 0 1")
        self.clic("e1")
        self.assertEqual(self.p.marcas.get("g1"), "invalido")
        antes = self.p.fen
        self.clic("g1")
        self.assertEqual(self.p.fen, antes)               # posición y turno se conservan
        self.assertIn("atacada", self.ultimo_error())
        self.assertEqual(self.p.seleccion, "e1")          # el rey sigue elegido
        self.clic("c1")                                   # el largo sí vale
        self.assertEqual(self.piezas().get("c1"), "K")

    def test_enroque_sin_derecho_explica_el_motivo(self):
        self.asistente_desde("4k3/8/8/8/8/8/8/R3K2R w Q - 0 1")
        self.clic("e1", "g1")
        self.assertIn("derecho", self.ultimo_error())

    def test_captura_amarilla_y_pieza_eliminada(self):
        self.asistente_desde("4k3/8/8/3q4/8/4N3/8/4K3 w - - 0 1")
        self.clic("e3")
        self.assertEqual(self.p.marcas.get("d5"), "capturar")
        self.clic("d5")
        self.assertEqual(self.piezas().get("d5"), "N")
        self.assertNotIn("e3", self.piezas())
        self.assertNotIn("q", self.piezas().values())

    def test_captura_al_paso(self):
        self.p.cambiar_modo("asistente")
        for jugada in ("e2e4", "a7a6", "e4e5", "d7d5"):
            self.assertTrue(self.p.jugar(jugada), self.avisos)
        self.clic("e5")
        self.assertEqual(self.p.marcas.get("d6"), "capturar Al paso")
        self.clic("d6")
        self.assertEqual(self.piezas().get("d6"), "P")
        self.assertNotIn("d5", self.piezas())             # el peón capturado desaparece

    def test_al_paso_caduca_en_la_jugada_siguiente(self):
        self.p.cambiar_modo("asistente")
        for jugada in ("e2e4", "a7a6", "e4e5", "d7d5", "h2h3", "h7h6"):
            self.assertTrue(self.p.jugar(jugada))
        self.assertFalse(self.p.jugar("e5d6"))

    def test_promocion_con_eleccion_de_pieza(self):
        self.asistente_desde("8/4P3/8/8/8/8/k7/4K3 w - - 0 1")
        preguntas = []
        self.p.promocion.connect(lambda de, a: preguntas.append((de, a)))
        self.clic("e7")
        self.assertEqual(self.p.marcas.get("e8"), "mover Corona")
        self.clic("e8")
        self.assertEqual(preguntas, [("e7", "e8")])       # la interfaz pregunta la pieza
        self.assertTrue(self.p.jugar("e7e8n"))            # el usuario elige caballo
        self.assertEqual(self.piezas().get("e8"), "N")

    def test_jaque_rey_morado_y_pieza_clavada(self):
        self.asistente_desde("4k3/4r3/8/8/8/8/4B3/4K3 w - - 0 1")
        self.assertIsNone(self.p.jaque())
        self.clic("e2")
        self.assertTrue(all(m == "invalido" for m in self.p.marcas.values()))
        self.clic("d3")
        self.assertIn("clavada", self.ultimo_error())
        self.asistente_desde("4k3/8/8/8/8/8/4r3/4K3 w - - 0 1")
        self.assertEqual(self.p.jaque(), "e1")

    def test_rey_no_puede_ir_a_casilla_atacada(self):
        self.asistente_desde("4k3/8/8/8/8/8/3r4/4K3 w - - 0 1")
        self.clic("e1")
        self.assertEqual(self.p.marcas.get("f2"), "invalido")
        self.assertEqual(self.p.marcas.get("d2"), "capturar")
        self.clic("f2")
        self.assertIn("jaque", self.ultimo_error())

    def test_destino_con_pieza_propia_en_rojo(self):
        self.p.cambiar_modo("asistente")
        self.clic("e1")
        self.assertEqual(self.p.marcas.get("d2"), "invalido")
        # Un clic en una pieza propia la elige (así funciona la interfaz); escrita, se explica.
        self.assertFalse(self.p.jugar("e1d2"))
        self.assertIn("propia", self.ultimo_error())

    def test_jugadas_escritas_en_notacion_algebraica(self):
        self.p.cambiar_modo("asistente")
        for jugada in ("e4", "e5", "Cf3", "Cc6", "Ab5", "Cf6", "O-O"):
            self.assertTrue(self.p.jugar(jugada), (jugada, self.avisos))
        self.assertEqual(self.p.jugadas[-1], "e1g1")
        self.assertFalse(self.p.jugar("Cf4"))
        self.assertTrue(self.ultimo_error())

    def test_jaque_mate_termina_la_partida(self):
        self.p.cambiar_modo("asistente")
        for jugada in ("f2f3", "e7e5", "g2g4", "d8h4"):
            self.assertTrue(self.p.jugar(jugada))
        self.assertEqual(self.p.fase, "terminada")
        self.assertEqual(self.p.resultado, "Jaque mate. Ganan las negras.")
        self.assertEqual(self.p.jaque(), "e1")

    def test_ahogado(self):
        self.asistente_desde("7k/8/6K1/8/8/8/5Q2/8 w - - 0 1")
        self.assertTrue(self.p.jugar("f2f7"))
        self.assertEqual(self.p.resultado, "Tablas por ahogado.")

    def test_triple_repeticion_cuenta_la_posicion_inicial(self):
        self.p.cambiar_modo("asistente")
        vueltas = ["g1f3", "g8f6", "f3g1", "f6g8"] * 2
        for jugada in vueltas[:-1]:
            self.assertTrue(self.p.jugar(jugada))
            self.assertNotEqual(self.p.fase, "terminada")
        self.assertTrue(self.p.jugar(vueltas[-1]))
        self.assertEqual(self.p.resultado, "Tablas por triple repetición.")

    def test_saltar_turno(self):
        self.p.cambiar_modo("asistente")
        self.assertTrue(self.p.jugar("e2e4"))
        self.p.saltar_turno()
        self.assertEqual(self.p.turno, "w")
        self.assertEqual(self.p.fen.split()[3], "-")      # caduca el al paso
        self.assertEqual(len(self.p.historial), 1)        # nuevo historial
        self.asistente_desde("k7/8/8/8/8/8/4r3/4K3 w - - 0 1")
        self.p.saltar_turno()                              # en jaque no se permite
        self.assertEqual(self.p.turno, "w")
        self.assertIn("jaque", self.ultimo_error())

    def test_asignacion_rechaza_posicion_imposible(self):
        self.p.asignar("4k3/8/8/8/8/8/8/R3K3 w K - 0 1")  # enroque corto sin torre en h1
        self.assertNotEqual(self.p.base, "4k3/8/8/8/8/8/8/R3K3 w K - 0 1")
        self.assertIn("Enroque corto", self.ultimo_error())

    # -------------------------------- Asignación: quitar piezas una por una
    def tocar_tablero(self, casilla, dx=0.0, dy=0.0, boton="izquierdo"):
        """Clic real del ratón en `casilla`, corrido dx y dy (en fracción del lado) desde el centro."""
        from PySide6.QtCore import QPoint, Qt
        from PySide6.QtTest import QTest
        t = self.v.tablero
        r = t._rect(casilla)
        punto = QPoint(round(r.center().x() + dx * r.width()), round(r.center().y() + dy * r.width()))
        tecla = Qt.MouseButton.RightButton if boton == "derecho" else Qt.MouseButton.LeftButton
        QTest.mouseClick(t, tecla, Qt.KeyboardModifier.NoModifier, punto)

    def mostrar_asignacion(self):
        """Ventana visible con la posición inicial en el borrador de Asignación."""
        from interfaz import posicion
        self.v.show()
        QCoreApplication.processEvents()
        self.v._cargar_borrador(posicion.INICIAL)
        self.assertGreaterEqual(self.v.tablero._rect("e2").width(), 60)   # medidas holgadas

    def test_zona_de_la_pieza_es_75_por_ciento_centrada(self):
        self.mostrar_asignacion()
        t = self.v.tablero
        for casilla in ("a1", "e2", "h8"):
            casa, zona = t._rect(casilla), t.zona_pieza(casilla)
            self.assertAlmostEqual(zona.width(), .75 * casa.width())
            self.assertAlmostEqual(zona.height(), .75 * casa.height())
            self.assertAlmostEqual(zona.center().x(), casa.center().x())
            self.assertAlmostEqual(zona.center().y(), casa.center().y())

    def test_borrador_quita_la_pieza_tocada_dentro_de_su_zona(self):
        self.mostrar_asignacion()
        self.v.b_borrador.click()
        self.assertTrue(self.v.b_borrador.isChecked())
        self.tocar_tablero("e2", -.45, -.45)              # esquina de la casilla: fuera del 75 %
        self.assertEqual(self.v.borrador.get("e2"), "P")
        self.tocar_tablero("e2", -.33, .33)               # borde de la zona (llega a 0,375)
        self.assertNotIn("e2", self.v.borrador)
        self.tocar_tablero("d8")                          # una por una, sin volver a elegir
        self.assertNotIn("d8", self.v.borrador)
        self.assertEqual(len(self.v.borrador), 30)
        self.tocar_tablero("e4")                          # casilla vacía: no pasa nada
        self.assertEqual(len(self.v.borrador), 30)

    def test_clic_derecho_quita_solo_dentro_de_la_zona(self):
        self.mostrar_asignacion()
        self.tocar_tablero("g1", .45, .45, "derecho")
        self.assertEqual(self.v.borrador.get("g1"), "N")
        self.tocar_tablero("g1", .3, -.3, "derecho")
        self.assertNotIn("g1", self.v.borrador)

    def test_borrador_y_piezas_se_excluyen(self):
        self.mostrar_asignacion()
        self.v.b_borrador.click()
        self.v.botones_pieza["Q"].click()                 # elegir una pieza deja el borrador
        self.assertFalse(self.v.b_borrador.isChecked())
        self.tocar_tablero("e4")
        self.assertEqual(self.v.borrador.get("e4"), "Q")  # el clic pone, no borra
        self.v.b_borrador.click()                         # y el borrador suelta la pieza
        self.assertFalse(self.v.botones_pieza["Q"].isChecked())
        self.tocar_tablero("e4")
        self.assertNotIn("e4", self.v.borrador)

    def test_borrador_resalta_la_pieza_apuntada(self):
        from PySide6.QtCore import QEvent, QPointF, Qt
        from PySide6.QtGui import QMouseEvent
        self.mostrar_asignacion()
        t = self.v.tablero

        def mover(casilla, dx=0.0):
            r = t._rect(casilla)
            punto = QPointF(r.center().x() + dx * r.width(), r.center().y())
            QApplication.sendEvent(t, QMouseEvent(QEvent.Type.MouseMove, punto, t.mapToGlobal(punto),
                                                  Qt.MouseButton.NoButton, Qt.MouseButton.NoButton,
                                                  Qt.KeyboardModifier.NoModifier))
        mover("d7")
        self.assertIsNone(t._apuntada)                    # sin borrador no resalta
        self.v.b_borrador.click()
        mover("d7")
        self.assertEqual(t._apuntada, "d7")
        mover("d7", .45)                                  # fuera de la zona
        self.assertIsNone(t._apuntada)
        mover("d7")
        self.tocar_tablero("d7")
        self.assertIsNone(t._apuntada)                    # la pieza ya no está

    def test_borrador_no_actua_fuera_de_asignacion(self):
        self.mostrar_asignacion()
        self.v.b_borrador.click()
        self.v._confirmar()
        self.p.cambiar_modo("asistente")
        self.tocar_tablero("e2")                          # en el Asistente el clic elige la pieza
        self.assertEqual(self.p.seleccion, "e2")
        self.assertEqual(self.piezas().get("e2"), "P")

    # --------------------------------------------------------- Juego y Demo
    def test_modo_juego_el_sistema_responde(self):
        self.p.cambiar_modo("juego")
        self.p.nivel_rival = 3
        self.p.iniciar()
        self.assertTrue(self.p.jugar("e2e4"))
        self.assertTrue(esperar(lambda: len(self.p.jugadas) == 2), "el sistema no respondió")
        self.assertEqual(self.p.turno, "w")
        self.assertIn("Nivel Avanzado", motor.ultimo_analisis())

    def test_interfaz_responde_mientras_calcula_el_avanzado(self):
        # Posición de medio juego donde el Avanzado tarda; un temporizador de Qt cuenta
        # cuántas veces corre el ciclo de eventos mientras el motor calcula en otro hilo.
        self.p.asignar("r1bq1rk1/pp2bppp/2n1pn2/2pp4/3P4/2PBPN2/PP1N1PPP/R2QK2R w KQ - 0 1")
        self.p.cambiar_modo("demo")
        self.p.niveles = {"w": 3, "b": 3}
        ticks = []
        reloj = QTimer()
        reloj.timeout.connect(lambda: ticks.append(time.monotonic()))
        reloj.start(10)
        self.p.iniciar()
        self.assertTrue(self.p.calculando)
        self.p.pausar()                                    # Pausar durante el cálculo
        self.assertTrue(esperar(lambda: not self.p.calculando))
        reloj.stop()
        self.assertGreater(len(ticks), 5)                  # la ventana siguió viva
        self.assertEqual(self.p.fase, "pausada")
        self.assertEqual(len(self.p.jugadas), 0)           # posición y turno intactos
        self.p.reanudar()
        self.assertTrue(esperar(lambda: len(self.p.jugadas) >= 1))

    def test_modo_demo_hasta_el_final(self):
        self.p.cambiar_modo("demo")
        self.p.niveles = {"w": 3, "b": 1}
        self.p.intervalo = 0.0
        self.p.iniciar()
        self.assertTrue(esperar(lambda: self.p.fase == "terminada", 180), self.p.jugadas)
        self.assertEqual(self.p.resultado, "Jaque mate. Ganan las blancas.")


if __name__ == "__main__":
    unittest.main()
