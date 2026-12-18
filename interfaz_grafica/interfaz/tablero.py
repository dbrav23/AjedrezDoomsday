"""Dibuja el tablero y convierte los clics en casillas como "e4"."""
from PySide6.QtCore import QPointF, QRectF, Qt, QVariantAnimation, Signal
from PySide6.QtGui import QPainter, QPen, QPixmap
from PySide6.QtSvg import QSvgRenderer
from PySide6.QtWidgets import QWidget

from . import tema as T

NOMBRES = {"p": "peon", "n": "caballo", "b": "alfil", "r": "torre", "q": "dama", "k": "rey"}
ZONA_PIEZA = .75           # lado de la zona que se toca para quitar una pieza, en fracción de la casilla
_dibujos = {}


def pintar_pieza(p, pieza, rect):
    if pieza not in _dibujos:
        bando = "blanco" if pieza.isupper() else "negro"
        _dibujos[pieza] = QSvgRenderer(str(T.CARPETA / "piezas" / f"{NOMBRES[pieza.lower()]}_{bando}.svg"))
    _dibujos[pieza].render(p, rect)


def imagen_pieza(pieza, lado):
    img = QPixmap(lado, lado)
    img.fill(Qt.GlobalColor.transparent)
    p = QPainter(img)
    pintar_pieza(p, pieza, QRectF(0, 0, lado, lado))
    p.end()
    return img


def imagen_svg(nombre, lado):
    """Dibujo SVG de la carpeta de la interfaz (como borrador.svg) en un cuadrado de `lado` px."""
    img = QPixmap(lado, lado)
    img.fill(Qt.GlobalColor.transparent)
    p = QPainter(img)
    QSvgRenderer(str(T.CARPETA / nombre)).render(p, QRectF(0, 0, lado, lado))
    p.end()
    return img


class Tablero(QWidget):
    clic = Signal(str)
    clic_derecho = Signal(str)
    coronar = Signal(str)          # jugada completa, o "" si se canceló
    quitar = Signal(str)           # Asignación de tablero: casilla de la pieza a borrar

    def __init__(self):
        super().__init__()
        self.setMinimumSize(400, 400)
        self.piezas, self.marcas = {}, {}
        self.seleccion = self.jaque = self.ultima = None
        self.girado = False        # True: negras abajo
        self._corona = None        # (origen, destino) mientras se elige la pieza
        self._viaje = None         # (origen, destino, avance de 0 a 1)
        self.editando = False      # Asignación de tablero: el clic derecho quita piezas
        self.borrando = False      # borrador elegido: el clic izquierdo también quita
        self._apuntada = None      # pieza bajo el ratón mientras se usa el borrador
        self.setMouseTracking(True)
        self._reloj = QVariantAnimation(self, startValue=0.0, endValue=1.0, duration=180)
        self._reloj.valueChanged.connect(self._avanzar)

    def mostrar(self, piezas, marcas=None, seleccion=None, jaque=None, ultima=None, girado=False,
                editando=False, borrando=False):
        self.piezas, self.marcas, self.seleccion = piezas, marcas or {}, seleccion
        self.jaque, self.ultima, self.girado = jaque, ultima, girado
        self.editando, self.borrando = editando, editando and borrando
        if not self.borrando or self._apuntada not in piezas:   # se borró o se dejó el borrador
            self._apuntar(None)
        self.update()

    def animar(self, de, a):
        self._viaje = (de, a, 0.0)
        self._reloj.stop()
        self._reloj.start()

    def _avanzar(self, t):
        if self._viaje:
            self._viaje = None if t >= 1 else (*self._viaje[:2], t)
        self.update()

    def preguntar_corona(self, de, a):
        self._corona = (de, a)
        self.update()

    # ------------------------------------------------------- píxeles y casillas
    def _medidas(self):
        """Esquina superior izquierda del tablero y lado de una casilla."""
        lado = (min(self.width(), self.height()) - 26) // 8
        return (self.width() - 26 - 8 * lado) / 2 + 26, (self.height() - 26 - 8 * lado) / 2, lado

    def _rect(self, casilla):
        x, y, lado = self._medidas()
        col, fila = "abcdefgh".index(casilla[0]), int(casilla[1]) - 1
        if self.girado:
            col, fila = 7 - col, 7 - fila
        return QRectF(x + col * lado, y + (7 - fila) * lado, lado, lado)

    def _casilla(self, punto):
        x, y, lado = self._medidas()
        col, fila = int((punto.x() - x) // lado), 7 - int((punto.y() - y) // lado)
        if not (0 <= col < 8 and 0 <= fila < 8):
            return None
        if self.girado:
            col, fila = 7 - col, 7 - fila
        return "abcdefgh"[col] + str(fila + 1)

    def zona_pieza(self, casilla):
        """Cuadrado centrado en la casilla, de lado ZONA_PIEZA (75 %) del de la casilla."""
        r = self._rect(casilla)
        m = r.width() * (1 - ZONA_PIEZA) / 2
        return r.adjusted(m, m, -m, -m)

    def pieza_en(self, punto):
        """Casilla de la pieza tocada en `punto`, solo si cae dentro de su zona; si no, None."""
        casilla = self._casilla(punto)
        if casilla in self.piezas and self.zona_pieza(casilla).contains(punto):
            return casilla
        return None

    def mousePressEvent(self, e):
        if self._corona:
            de, a = self._corona
            elegida = next((t for t, r in self._opciones() if r.contains(e.position())), None)
            self._corona = None
            self.coronar.emit(de + a + elegida if elegida else "")
            self.update()
            return
        derecho = e.button() == Qt.MouseButton.RightButton
        if self.editando and (derecho or self.borrando):
            casilla = self.pieza_en(e.position())
            if casilla:
                self.quitar.emit(casilla)
            return
        casilla = self._casilla(e.position())
        if casilla:
            (self.clic_derecho if derecho else self.clic).emit(casilla)

    def mouseMoveEvent(self, e):
        self._apuntar(self.pieza_en(e.position()) if self.borrando else None)

    def leaveEvent(self, _):
        self._apuntar(None)

    def _apuntar(self, casilla):
        """Resalta en rojo la zona de la pieza que se borraría con el próximo clic."""
        if casilla == self._apuntada:
            return
        self._apuntada = casilla
        if casilla:
            self.setCursor(Qt.CursorShape.PointingHandCursor)
        else:
            self.unsetCursor()
        self.update()

    # ------------------------------------------------------------------- dibujo
    def paintEvent(self, _):
        p = QPainter(self)
        p.setRenderHint(QPainter.RenderHint.Antialiasing)
        x, y, lado = self._medidas()
        for i in range(64):
            casilla = "abcdefgh"[i % 8] + str(i // 8 + 1)
            p.fillRect(self._rect(casilla), T.color(T.CLARA if (i % 8 + i // 8) % 2 else T.OSCURA))
        for casilla in self.ultima or ():
            p.fillRect(self._rect(casilla), T.color("#1B2730", 88))
        if self.seleccion:
            self._marco(p, self.seleccion, T.ELEGIDA)
        if self.jaque:
            self._marco(p, self.jaque, T.JAQUE)
        for casilla, marca in self.marcas.items():
            tipo = marca.split()[0]
            if tipo == "capturar":
                self._marco(p, casilla, T.AMARILLO)
            elif tipo == "error":
                self._marco(p, casilla, T.ROJO)
            else:
                p.fillRect(self._rect(casilla), T.color(T.VERDE if tipo == "mover" else T.ROJO, 85))

        margen = lado * .05
        for casilla, pieza in self.piezas.items():
            r = self._rect(casilla)
            if self._viaje and casilla == self._viaje[1]:
                inicio, t = self._rect(self._viaje[0]), self._viaje[2]
                r.moveTopLeft(inicio.topLeft() + (r.topLeft() - inicio.topLeft()) * t)
            pintar_pieza(p, pieza, r.adjusted(margen, margen, -margen, -margen))
        if self._apuntada:
            p.setPen(QPen(T.color(T.ROJO), 3))
            p.setBrush(T.color(T.ROJO, 55))
            p.drawRoundedRect(self.zona_pieza(self._apuntada), 6, 6)

        for casilla, marca in self.marcas.items():
            self._etiqueta(p, casilla, *(marca.split(maxsplit=1) + [""])[:2])
        self._coordenadas(p, x, y, lado)
        if self._corona:
            p.fillRect(QRectF(x, y, 8 * lado, 8 * lado), T.color("#0B0F13", 165))
            for tipo, r in self._opciones():
                p.fillRect(r.adjusted(1, 1, -1, -1), T.color(T.CLARA))
                blanca = self._corona[1][1] == "8"
                pintar_pieza(p, tipo.upper() if blanca else tipo, r.adjusted(5, 5, -5, -5))
        p.end()

    def _marco(self, p, casilla, hexa):
        p.setPen(QPen(T.color(hexa), 6))
        p.setBrush(T.color(hexa, 70))
        p.drawRect(self._rect(casilla).adjusted(3, 3, -3, -3))

    def _etiqueta(self, p, casilla, tipo, texto):
        """Punto verde, equis roja y nombre de las jugadas especiales."""
        r = self._rect(casilla)
        lado = r.width()
        p.setPen(Qt.PenStyle.NoPen)
        if tipo == "mover":
            p.setBrush(T.color(T.VERDE))
            p.drawEllipse(r.center(), lado * .16, lado * .16)
        elif tipo in ("invalido", "error"):
            c, k = r.topRight() + QPointF(-lado * .17, lado * .17), lado * .05
            p.setBrush(T.color(T.ROJO))
            p.drawEllipse(c, lado * .12, lado * .12)
            p.setPen(QPen(T.color("#FFFFFF"), 2))
            p.drawLine(c + QPointF(-k, -k), c + QPointF(k, k))
            p.drawLine(c + QPointF(-k, k), c + QPointF(k, -k))
        if texto:
            zona = QRectF(r.x() + 3, r.bottom() - lado * .25, lado - 6, lado * .21)
            p.setPen(Qt.PenStyle.NoPen)
            p.setBrush(T.color(T.FONDO, 235))
            p.drawRoundedRect(zona, 3, 3)
            p.setPen(T.color(T.TEXTO))
            p.setFont(T.letra(lado * .14, True))
            p.drawText(zona, Qt.AlignmentFlag.AlignCenter, texto)

    def _coordenadas(self, p, x, y, lado):
        p.setPen(T.color(T.SUAVE))
        p.setFont(T.letra(max(13, lado * .17)))
        for i in range(8):
            k = 7 - i if self.girado else i
            p.drawText(QRectF(x + i * lado, y + 8 * lado, lado, 26), Qt.AlignmentFlag.AlignCenter, "abcdefgh"[k])
            p.drawText(QRectF(x - 26, y + (7 - i) * lado, 24, lado), Qt.AlignmentFlag.AlignCenter, str(k + 1))

    def _opciones(self):
        """Las cuatro piezas para coronar, en columna desde la casilla de llegada."""
        r = self._rect(self._corona[1])
        paso = r.height() if r.y() < self.height() / 2 else -r.height()
        return [(t, r.translated(0, i * paso)) for i, t in enumerate("qrbn")]
