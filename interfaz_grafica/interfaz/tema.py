"""Colores y estilo de la interfaz."""
from pathlib import Path

from PySide6.QtGui import QColor, QFont, QFontDatabase

CARPETA = Path(__file__).parent

FONDO, PANEL, BOTON, LINEA = "#11161B", "#182027", "#222C35", "#31404C"
TEXTO, SUAVE = "#EDF1F3", "#A3B1BC"
CLARA, OSCURA = "#B4C1CA", "#647A8A"                          # casillas
BLANCAS, NEGRAS = "#F7F4EA", "#4C86FF"                        # bandos
VERDE, AMARILLO, ROJO = "#27C06A", "#F4C22B", "#EC4A4F"       # destinos
ELEGIDA, JAQUE = "#2CCBE0", "#B583FF"

ESTILO = f"""
* {{ font-family: "Fira Sans"; font-size: 15px; color: {TEXTO}; }}
QMainWindow, QWidget#fondo {{ background: {FONDO}; }}
QWidget#panel {{ background: {PANEL}; }}
QLabel {{ background: transparent; }}
QLabel#grande {{ font-size: 25px; font-weight: 600; }}
QLabel#titulo {{ font-size: 21px; font-weight: 600; }}
QLabel#seccion {{ font-weight: 600; }}
QLabel#suave {{ color: {SUAVE}; font-size: 14px; }}

QPushButton {{ background: {BOTON}; border: 1px solid {LINEA}; border-radius: 6px; padding: 9px 12px; }}
QPushButton:hover {{ background: #2B3843; }}
QPushButton:focus {{ border-color: {SUAVE}; }}
QPushButton:disabled {{ color: #5E6C77; }}
QPushButton#principal {{ background: {BLANCAS}; color: #14191E; font-weight: 600; }}
QPushButton#menu {{ text-align: left; background: transparent; border: none; font-size: 17px;
  color: {SUAVE}; padding: 11px 14px; }}
QPushButton#menu:hover {{ color: {TEXTO}; }}
QPushButton#menu:checked {{ background: {BOTON}; color: {TEXTO}; font-weight: 600; }}
QPushButton#opcion {{ border-radius: 0; background: {PANEL}; color: {SUAVE}; }}
QPushButton#opcion:checked {{ background: #3A4A57; color: {TEXTO}; font-weight: 600; }}
QPushButton#pieza {{ background: #7F94A3; padding: 0; }}
QPushButton#pieza:checked {{ background: {CLARA}; border: 3px solid {ELEGIDA}; }}

QLineEdit {{ background: {FONDO}; border: 1px solid {LINEA}; border-radius: 6px; padding: 8px 10px; }}
QLineEdit:focus {{ border-color: {TEXTO}; }}
QCheckBox::indicator {{ width: 17px; height: 17px; border: 1px solid #5B6F7D; border-radius: 4px; }}
QCheckBox::indicator:checked {{ background: {TEXTO}; image: url("{(CARPETA / 'visto.svg').as_posix()}"); }}
QSlider::groove:horizontal {{ height: 4px; background: {LINEA}; border-radius: 2px; }}
QSlider::handle:horizontal {{ width: 18px; margin: -7px 0; border-radius: 9px; background: {TEXTO}; }}
QTableWidget {{ background: transparent; border: none; }}
QTabWidget::pane {{ border: none; border-top: 1px solid {LINEA}; }}
QTabBar::tab {{ background: transparent; color: {SUAVE}; padding: 7px 16px; border: none;
  border-bottom: 2px solid transparent; font-weight: 600; }}
QTabBar::tab:selected {{ color: {TEXTO}; border-bottom-color: {TEXTO}; }}
QTextBrowser {{ background: {FONDO}; border: 1px solid {LINEA}; border-radius: 6px; padding: 4px; }}
QComboBox {{ background: {BOTON}; border: 1px solid {LINEA}; border-radius: 6px; padding: 8px 10px; }}
QComboBox QAbstractItemView {{ background: {BOTON}; selection-background-color: #3A4A57; }}
QScrollBar:vertical {{ background: transparent; width: 10px; }}
QScrollBar::handle:vertical {{ background: {LINEA}; border-radius: 5px; min-height: 30px; }}
QScrollBar::add-line, QScrollBar::sub-line, QScrollBar::add-page, QScrollBar::sub-page {{ background: none; height: 0; }}
"""


def aplicar(app):
    app.setStyle("Fusion")
    for f in (CARPETA / "fuentes").glob("*.ttf"):
        QFontDatabase.addApplicationFont(str(f))
    app.setStyleSheet(ESTILO)


def color(hexa, alfa=255):
    c = QColor(hexa)
    c.setAlpha(alfa)
    return c


def letra(px, negrita=False):
    f = QFont("Fira Sans")
    f.setPixelSize(int(px))
    f.setWeight(QFont.Weight.DemiBold if negrita else QFont.Weight.Normal)
    return f
