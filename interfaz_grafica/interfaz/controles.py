"""Piezas pequeñas de la ventana."""
from PySide6.QtCore import QPointF, QRectF, Qt, Signal
from PySide6.QtGui import QPainter
from PySide6.QtWidgets import QButtonGroup, QHBoxLayout, QLabel, QPushButton, QVBoxLayout, QWidget

from . import tema as T


def texto(contenido="", estilo="", ajustar=False):
    e = QLabel(contenido, objectName=estilo)
    e.setWordWrap(ajustar)
    return e


def boton(nombre, accion, principal=False):
    b = QPushButton(nombre, objectName="principal" if principal else "")
    b.clicked.connect(lambda: accion())
    return b


def fila(*cosas):
    """Widgets uno al lado del otro."""
    w = QWidget()
    caja = QHBoxLayout(w)
    caja.setContentsMargins(0, 0, 0, 0)
    for c in cosas:
        caja.addWidget(c)
    return w


def columna(*cosas, espacio=10):
    """Widgets uno debajo del otro."""
    w = QWidget()
    caja = QVBoxLayout(w)
    caja.setContentsMargins(0, 0, 0, 0)
    caja.setSpacing(espacio)
    for c in cosas:
        caja.addWidget(c)
    return w


class Opciones(QWidget):
    """Botones de los que solo uno queda marcado, como Básico, Medio, Avanzado."""
    cambiado = Signal(object)

    def __init__(self, opciones, valor):
        super().__init__()
        caja = QHBoxLayout(self)
        caja.setContentsMargins(0, 0, 0, 0)
        caja.setSpacing(0)
        self.grupo = QButtonGroup(self)
        self.valores = [v for _, v in opciones]
        for i, (nombre, v) in enumerate(opciones):
            b = QPushButton(nombre, objectName="opcion")
            b.setCheckable(True)
            b.setChecked(v == valor)
            self.grupo.addButton(b, i)
            caja.addWidget(b, 1)
        self.grupo.idClicked.connect(lambda i: self.cambiado.emit(self.valores[i]))

    def poner(self, valor):
        self.grupo.button(self.valores.index(valor)).setChecked(True)

    def valor(self):
        return self.valores[self.grupo.checkedId()]


class Jugador(QWidget):
    """Franja con el bando, quién lo controla y la señal de turno."""

    def __init__(self):
        super().__init__()
        self.setFixedHeight(40)
        self.datos = ("w", "", False)

    def mostrar(self, bando, quien, en_turno):
        self.datos = (bando, quien, en_turno)
        self.update()

    def paintEvent(self, _):
        bando, quien, en_turno = self.datos
        p = QPainter(self)
        p.setRenderHint(QPainter.RenderHint.Antialiasing)
        p.setPen(Qt.PenStyle.NoPen)
        zona = QRectF(26, 2, self.width() - 26, 36)
        if en_turno:
            p.setBrush(T.color(T.BOTON))
            p.drawRoundedRect(zona, 6, 6)
        p.setBrush(T.color(T.BLANCAS if bando == "w" else T.NEGRAS))
        p.drawEllipse(QPointF(45, 20), 7, 7)
        p.setPen(T.color(T.TEXTO))
        p.setFont(T.letra(17, True))
        p.drawText(zona.adjusted(36, 0, 0, 0), Qt.AlignmentFlag.AlignVCenter,
                   "Blancas" if bando == "w" else "Negras")
        p.setFont(T.letra(15))
        if en_turno:
            p.drawText(zona.adjusted(0, 0, -12, 0),
                       Qt.AlignmentFlag.AlignVCenter | Qt.AlignmentFlag.AlignRight, "En turno")
        p.setPen(T.color(T.SUAVE))
        p.drawText(zona.adjusted(110, 0, 0, 0), Qt.AlignmentFlag.AlignVCenter, quien)
        p.end()


class MatrizLED(QWidget):
    """Vista previa de los colores que tendrá la matriz 8 x 8."""

    def __init__(self):
        super().__init__()
        self.setFixedSize(224, 224)
        self.colores = {}          # {"e2": "#FFFFFF"}

    def mostrar(self, piezas, marcas, seleccion, jaque):
        self.colores = {c: "#FFFFFF" if p.isupper() else "#2F6BFF" for c, p in piezas.items()}
        if jaque:
            self.colores[jaque] = T.JAQUE
        if seleccion:
            self.colores[seleccion] = T.ELEGIDA
        tonos = {"mover": T.VERDE, "capturar": T.AMARILLO, "error": T.ROJO}
        for casilla, marca in marcas.items():
            if marca.split()[0] in tonos:
                self.colores[casilla] = tonos[marca.split()[0]]
        self.update()

    def paintEvent(self, _):
        p = QPainter(self)
        p.setRenderHint(QPainter.RenderHint.Antialiasing)
        p.setPen(Qt.PenStyle.NoPen)
        p.setBrush(T.color("#080B0E"))
        p.drawRoundedRect(self.rect(), 8, 8)
        for i in range(64):
            centro = QPointF(14 + i % 8 * 28, 14 + (7 - i // 8) * 28)
            hexa = self.colores.get("abcdefgh"[i % 8] + str(i // 8 + 1))
            if hexa:
                p.setBrush(T.color(hexa, 60))
                p.drawEllipse(centro, 12, 12)
            p.setBrush(T.color(hexa or "#1A2229"))
            p.drawEllipse(centro, 7, 7)
        p.end()
