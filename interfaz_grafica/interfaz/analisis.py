"""Pestaña Análisis: muestra cómo decidió el motor (sección X del enunciado: "el grupo
acreditará la profundidad de búsqueda al mostrar las variantes analizadas y explicar la
elección de la jugada en cada nivel").

Se llena sola cada vez que juega el sistema (Modo Juego y Modo Demo). Con el botón
"Analizar esta posición" se analiza la posición del tablero con el nivel elegido, sin jugar
nada: así se comparan los tres niveles en una posición de prueba.

El análisis corre en un hilo aparte y el motor en C++ suelta el GIL: la ventana sigue
respondiendo mientras calcula. El resultado vuelve al hilo de la ventana con una señal.
"""
import html
import threading

from PySide6.QtCore import Signal
from PySide6.QtWidgets import QDialog, QTextBrowser, QVBoxLayout, QWidget

import conexion_motor as motor  # puente con el motor en C++ (conexion_motor.py)
from . import tema as T
from .controles import Opciones, boton, columna, fila, texto
from .posiciones_prueba import POSICIONES

NIVELES = [("Básico", 1), ("Medio", 2), ("Avanzado", 3)]
FILAS_EN_PANEL = 10   # alternativas que se ven en el panel; "Ver en grande" las muestra todas


def _e(x):
    return html.escape(str(x))


def _miles(n):
    return f"{n:,}".replace(",", " ")


def _tabla(encabezados, filas, resaltar_primera=False):
    """Tabla HTML. `encabezados`: [(título, ancho en %)]. Las celdas ya vienen escapadas.
    Todas las columnas menos la última no se parten en dos renglones (el panel es angosto)."""
    ultima = len(encabezados) - 1
    nowrap = ["white-space:nowrap;" if i < ultima else "" for i in range(len(encabezados))]
    celdas = "".join(f'<th align="left" width="{ancho}%" style="{nowrap[i]} color:{T.SUAVE}">{_e(h)}</th>'
                     for i, (h, ancho) in enumerate(encabezados))
    cuerpo = []
    for i, f in enumerate(filas):
        estilo = "font-weight:600;" if resaltar_primera and i == 0 else ""
        tds = "".join(f'<td style="{nowrap[j]}{estilo}">{c}</td>' for j, c in enumerate(f))
        cuerpo.append(f"<tr>{tds}</tr>")
    return (f'<table width="100%" cellspacing="0" cellpadding="3"><tr>{celdas}</tr>'
            f'{"".join(cuerpo)}</table>')


def como_html(a, max_filas=None):
    """Arma el texto de la pestaña a partir de un motor.Analisis."""
    partes = [
        f'<p style="color:{T.SUAVE}">Nivel <b style="color:{T.TEXTO}">{_e(a.nombre_nivel)}</b> · '
        f'{a.profundidad} semijugada{"s" if a.profundidad != 1 else ""} · '
        f'{_miles(a.posiciones)} posiciones analizadas · {a.segundos:.3f} s · juegan las {_e(a.bando)}</p>']
    if a.cancelado:
        partes.append(f'<p style="color:{T.ROJO}">Cálculo cancelado: este resultado no se juega.</p>')
    if a.jugada is None:
        partes.append("<p>No hay jugadas legales.</p>")
        return "".join(partes)

    partes.append(f'<p style="font-size:19px"><b>Elegida: {_e(a.san)}</b> ({_e(a.valor)})</p>')
    partes.append(f"<p>{_e(a.por_que)}</p>")
    prueba = next((x for x in POSICIONES if x.fen.split()[:4] == a.fen.split()[:4]), None)
    if prueba:
        partes.append(f'<p style="color:{T.SUAVE}"><b>Posición de prueba.</b> {_e(prueba.guion)}</p>')

    # Alternativas: todas las jugadas legales con su valor y la línea que lo justifica.
    alternativas = a.alternativas if max_filas is None else a.alternativas[:max_filas]
    filas = [(str(i), _e(v.jugada), _e(v.valor),
              f'{_e(v.linea)}<br><span style="color:{T.SUAVE}; font-size:13px; font-weight:400">'
              f'{_e(v.detalle)}</span>')
             for i, v in enumerate(alternativas, 1)]
    bloque_alternativas = [f"<h4>Alternativas analizadas ({len(a.alternativas)})</h4>",
                           _tabla((("#", 5), ("Jugada", 14), ("Valor", 17), ("Línea esperada", 64)), filas, True)]
    if len(alternativas) < len(a.alternativas):
        bloque_alternativas.append(f'<p style="color:{T.SUAVE}">… y {len(a.alternativas) - len(alternativas)} '
                                   f'más (botón «Ver en grande»).</p>')

    # Defensas: todas las respuestas del rival a la jugada elegida, con la réplica propia.
    # En un mate se muestran todas, porque son lo que hay que explicar primero.
    da_mate = a.valor.startswith("mate")
    bloque_defensas = []
    if a.defensas:
        defensas = a.defensas if max_filas is None or da_mate else a.defensas[:max_filas]
        filas = [(_e(d.jugada), _e(" ".join(d.linea.split()[2:]) or "—"), _e(d.valor)) for d in defensas]
        bloque_defensas = [f"<h4>Defensas del rival a {_e(a.san)} ({len(a.defensas)})</h4>",
                           _tabla((("Respuesta", 30), ("Réplica propia", 45), ("Valor", 25)), filas, True)]
        if len(defensas) < len(a.defensas):
            bloque_defensas.append(f'<p style="color:{T.SUAVE}">… y {len(a.defensas) - len(defensas)} más '
                                   "(botón «Ver en grande»).</p>")
    elif a.profundidad <= 1:
        bloque_defensas = [f'<p style="color:{T.SUAVE}">Con una semijugada no se analiza la respuesta '
                           "del rival.</p>"]

    partes += bloque_defensas + bloque_alternativas if da_mate else bloque_alternativas + bloque_defensas
    return "".join(partes)


class PanelAnalisis(QWidget):
    _listo = Signal(int, object, str)   # número de pedido, motor.Analisis (o None), error

    def __init__(self, partida):
        super().__init__()
        self.p = partida
        self.analisis = None             # último motor.Analisis mostrado
        self.calculando = False
        self._pedido = 0                 # identifica el último pedido: se descartan los viejos
        self._dialogo = None

        self.nivel = Opciones(NIVELES, 3)
        self.b_analizar = boton("Analizar esta posición", self.analizar_posicion)
        self.b_grande = boton("Ver en grande", self.ver_en_grande)
        self.aviso = texto(estilo="suave", ajustar=True)
        self.vista = QTextBrowser()
        self.vista.setOpenLinks(False)
        caja = QVBoxLayout(self)
        caja.setContentsMargins(0, 8, 0, 0)
        caja.addWidget(columna(self.nivel, fila(self.b_analizar, self.b_grande), self.aviso, espacio=6))
        caja.addWidget(self.vista, 1)

        self._listo.connect(self._recibir)
        partida.analizado.connect(self.mostrar)
        partida.cambio.connect(self._revisar_vigencia)
        self.mostrar(None)

    # ------------------------------------------------------------- análisis
    def analizar_posicion(self):
        """Analiza la posición que muestra el tablero con el nivel elegido. No juega nada."""
        if self.calculando:
            return
        self._pedido += 1
        self.calculando = True
        self.b_analizar.setEnabled(False)
        self.b_analizar.setText("Calculando…")
        historial = list(self.p.historial[: self.p.vista + 1])
        nivel = self.nivel.valor()
        threading.Thread(target=self._calcular, args=(self._pedido, historial[-1], nivel, historial),
                         daemon=True).start()

    def _calcular(self, numero, fen, nivel, historial):
        # Corre en otro hilo; la respuesta vuelve a la ventana con la señal _listo.
        try:
            resultado, error = motor.analizar(fen, nivel, historial), ""
        except Exception as e:
            resultado, error = None, f"Error en motor.analizar: {type(e).__name__}: {e}"
        try:
            self._listo.emit(numero, resultado, error)
        except RuntimeError:             # la ventana se cerró mientras calculaba
            pass

    def _recibir(self, numero, resultado, error):
        if numero != self._pedido:
            return
        self.calculando = False
        self.b_analizar.setEnabled(True)
        self.b_analizar.setText("Analizar esta posición")
        if error:
            self.aviso.setText(error)
            return
        self.mostrar(resultado)

    # -------------------------------------------------------------- mostrar
    def mostrar(self, a):
        """Muestra un motor.Analisis (o el mensaje inicial si es None)."""
        self.analisis = a
        self.b_grande.setEnabled(a is not None)
        if a is None:
            self.vista.setHtml(f'<p style="color:{T.SUAVE}">Todavía no hay análisis. Se llena cuando juega el '
                               "sistema, o elegí un nivel y presioná «Analizar esta posición».</p>")
        else:
            self.vista.setHtml(como_html(a, FILAS_EN_PANEL))
            if self._dialogo is not None and self._dialogo.isVisible():
                self._dialogo.findChild(QTextBrowser).setHtml(como_html(a))
        self._revisar_vigencia()

    def _revisar_vigencia(self):
        """Avisa si el análisis no corresponde a la posición que muestra el tablero."""
        a, p = self.analisis, self.p
        if a is None or a.fen == p.fen:
            mensaje = ""
        elif p.vista >= 1 and p.historial[p.vista - 1] == a.fen and p.jugadas[p.vista - 1] == a.jugada:
            mensaje = f"Análisis de la posición anterior: explica la jugada {a.san}, ya jugada."
        else:
            mensaje = "Este análisis es de otra posición: presioná «Analizar esta posición» para actualizarlo."
        self.aviso.setText(mensaje)

    def ver_en_grande(self):
        """Ventana aparte con todas las alternativas y defensas (para el proyector)."""
        if self.analisis is None:
            return
        if self._dialogo is None:
            self._dialogo = QDialog(self.window())
            self._dialogo.setWindowTitle("Análisis del motor")
            self._dialogo.resize(980, 760)
            self._dialogo.setStyleSheet(f"background: {T.PANEL};")
            caja = QVBoxLayout(self._dialogo)
            caja.addWidget(QTextBrowser())
        self._dialogo.findChild(QTextBrowser).setHtml(como_html(self.analisis))
        self._dialogo.show()
        self._dialogo.raise_()
