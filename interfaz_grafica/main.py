"""Interfaz gráfica del ajedrez. Ejecutar: python main.py (o python interfaz_grafica/main.py desde la raíz)"""
import sys

from PySide6.QtWidgets import QApplication

from interfaz import tema
from interfaz.partida import Partida
from interfaz.ventana import Ventana

app = QApplication(sys.argv)
tema.aplicar(app)
ventana = Ventana(Partida())
ventana.showMaximized()
sys.exit(app.exec())
