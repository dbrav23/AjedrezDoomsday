"""Ventana principal: menú a la izquierda, tablero al centro y controles a la derecha."""
from PySide6.QtCore import QSize, Qt
from PySide6.QtGui import QIcon, QKeySequence, QShortcut
from PySide6.QtWidgets import (QAbstractItemView, QButtonGroup, QCheckBox, QComboBox, QGridLayout,
                               QHBoxLayout, QHeaderView, QLineEdit, QMainWindow, QPushButton, QSizePolicy,
                               QSlider, QTableWidget, QTableWidgetItem, QTabWidget, QVBoxLayout, QWidget)

from . import posicion
from . import tema as T
from .analisis import PanelAnalisis
from .controles import Jugador, MatrizLED, Opciones, boton, columna, fila, texto
from .partida import NIVELES
from .posiciones_prueba import POSICIONES
from .tablero import Tablero, imagen_pieza, imagen_svg

MODOS = {"asignacion": "Asignación de tablero", "asistente": "Modo Asistente",
         "juego": "Modo Juego", "demo": "Modo Demo"}
OPCIONES_NIVEL = [(nombre, n) for n, nombre in NIVELES.items()]


class Ventana(QMainWindow):
    def __init__(self, partida):
        super().__init__()
        self.p = partida
        self.setWindowTitle("Ajedrez mecatrónico")
        self.setMinimumSize(1120, 680)
        self.borrador, self.turno_borrador = posicion.leer(partida.base)
        self.pieza_elegida = None
        self.borrando = False      # Asignación: el borrador está elegido
        self._aviso = ("", False)

        fondo = QWidget(objectName="fondo")
        caja = QHBoxLayout(fondo)
        caja.setContentsMargins(0, 0, 0, 0)
        caja.setSpacing(0)
        caja.addWidget(self._crear_menu())
        caja.addWidget(self._crear_centro(), 1)
        caja.addWidget(self._crear_panel())
        self.setCentralWidget(fondo)

        partida.cambio.connect(self.refrescar)
        partida.aviso.connect(self._mostrar_aviso)
        partida.movida.connect(self.tablero.animar)
        partida.promocion.connect(self.tablero.preguntar_corona)
        self.tablero.clic.connect(self._clic)
        self.tablero.clic_derecho.connect(self._clic_derecho)
        self.tablero.quitar.connect(self._quitar)
        self.tablero.coronar.connect(lambda j: partida.jugar(j) if j else partida.soltar())
        QShortcut(QKeySequence("Left"), self, lambda: partida.ver(partida.vista - 1))
        QShortcut(QKeySequence("Right"), self, lambda: partida.ver(partida.vista + 1))
        self.refrescar()

    # ----------------------------------------------------------- partes fijas
    def _crear_menu(self):
        panel = QWidget(objectName="panel")
        panel.setFixedWidth(252)
        caja = QVBoxLayout(panel)
        caja.setContentsMargins(14, 22, 14, 18)
        caja.addWidget(texto("  Ajedrez\n  mecatrónico", "grande"))
        caja.addSpacing(14)
        grupo = QButtonGroup(self)
        for modo, nombre in MODOS.items():
            b = QPushButton(nombre, objectName="menu")
            b.setCheckable(True)
            b.setChecked(modo == "asignacion")
            b.clicked.connect(lambda _, m=modo: self.p.cambiar_modo(m))
            grupo.addButton(b)
            caja.addWidget(b)
        caja.addStretch(1)
        caja.addWidget(texto("Vista previa de la matriz", "seccion"))
        self.matriz = MatrizLED()
        caja.addWidget(self.matriz)
        return panel

    def _crear_centro(self):
        w = QWidget()
        caja = QVBoxLayout(w)
        caja.setContentsMargins(22, 18, 24, 10)
        self.titulo, self.detalle = texto(estilo="grande"), texto()
        self.titulo.setIndent(26)
        self.detalle.setIndent(26)
        self.arriba, self.abajo = Jugador(), Jugador()
        self.tablero = Tablero()
        for cosa in (self.titulo, self.detalle, self.arriba):
            caja.addWidget(cosa)
        caja.addWidget(self.tablero, 1)
        caja.addWidget(self.abajo)
        return w

    def _crear_panel(self):
        panel = QWidget(objectName="panel")
        panel.setFixedWidth(400)
        caja = QVBoxLayout(panel)
        caja.setContentsMargins(22, 20, 22, 14)
        # Cada modalidad tiene su grupo de controles; solo se muestra uno.
        self.grupos = {"asignacion": self._controles_asignacion(), "asistente": self._controles_asistente(),
                       "juego": self._controles_juego(), "demo": self._controles_demo()}
        for g in self.grupos.values():
            caja.addWidget(g)
        # Abajo, dos pestañas: la lista de jugadas y el análisis del motor.
        self.pestanas = QTabWidget()
        self.pestanas.addTab(self._crear_lista(), "Jugadas")
        self.analisis = PanelAnalisis(self.p)
        self.pestanas.addTab(self.analisis, "Análisis")
        caja.addWidget(self.pestanas, 1)
        caja.addStretch(0)
        return panel

    def _crear_lista(self):
        self.ayuda_lista = texto(estilo="suave", ajustar=True)
        self.tabla = QTableWidget(0, 3)
        self.tabla.horizontalHeader().hide()
        self.tabla.verticalHeader().hide()
        self.tabla.setShowGrid(False)
        self.tabla.setEditTriggers(QAbstractItemView.EditTrigger.NoEditTriggers)
        self.tabla.setSelectionMode(QAbstractItemView.SelectionMode.NoSelection)
        self.tabla.setFocusPolicy(Qt.FocusPolicy.NoFocus)
        self.tabla.horizontalHeader().setSectionResizeMode(QHeaderView.ResizeMode.Stretch)
        self.tabla.cellClicked.connect(self._clic_lista)
        lista = columna(self.ayuda_lista, self.tabla)
        lista.layout().setContentsMargins(0, 8, 0, 0)
        return lista

    # ------------------------------------------------- controles por modalidad
    def _controles_asignacion(self):
        rejilla = QWidget()
        g = QGridLayout(rejilla)
        g.setContentsMargins(0, 0, 0, 0)
        self.botones_pieza = {}
        for i, pieza in enumerate("KQRBNPkqrbnp"):
            b = QPushButton(objectName="pieza")
            b.setCheckable(True)
            b.setFixedHeight(46)
            b.setIcon(QIcon(imagen_pieza(pieza, 76)))
            b.setIconSize(QSize(38, 38))
            b.clicked.connect(lambda _, x=pieza: self._elegir_pieza(x))
            self.botones_pieza[pieza] = b
            g.addWidget(b, i // 6, i % 6)
        # Borrador: ocupa las dos filas, a la derecha de las piezas.
        self.b_borrador = QPushButton(objectName="pieza")
        self.b_borrador.setCheckable(True)
        self.b_borrador.setIcon(QIcon(imagen_svg("borrador.svg", 76)))
        self.b_borrador.setIconSize(QSize(34, 34))
        self.b_borrador.setSizePolicy(QSizePolicy.Policy.Preferred, QSizePolicy.Policy.Expanding)
        self.b_borrador.setToolTip("Borrador: hacé clic sobre una pieza para quitarla")
        self.b_borrador.setAccessibleName("Borrador")
        self.b_borrador.clicked.connect(self._elegir_borrador)
        g.addWidget(self.b_borrador, 0, 6, 2, 1)
        for c in range(7):
            g.setColumnStretch(c, 1)

        self.op_turno = Opciones([("Mueven blancas", "w"), ("Mueven negras", "b")], "w")
        self.op_turno.cambiado.connect(self._cambiar_turno)
        self.enroques = {k: QCheckBox(n) for k, n in (("K", "Corto blancas"), ("Q", "Largo blancas"),
                                                      ("k", "Corto negras"), ("q", "Largo negras"))}
        for c in self.enroques.values():
            c.setChecked(True)
        self.al_paso = QLineEdit()
        self.al_paso.setPlaceholderText("Casilla, por ejemplo d6")

        # Posiciones de prueba de la demostración, o cualquier FEN (las que traiga el profesor).
        self.pruebas = QComboBox()
        self.pruebas.addItem("Posiciones de prueba…")
        for prueba in POSICIONES:
            self.pruebas.addItem(prueba.nombre)
        self.pruebas.activated.connect(self._elegir_prueba)
        self.campo_fen = QLineEdit()
        self.campo_fen.setPlaceholderText("O pegá un FEN")
        self.campo_fen.returnPressed.connect(self._cargar_fen)
        return columna(
            texto("Posición de partida", "titulo"), rejilla,
            texto("Elegí una pieza y hacé clic en el tablero. Para quitar una: el borrador, o clic "
                  "derecho sobre la pieza.", "suave", True),
            fila(boton("Posición inicial", lambda: self._cargar_borrador(posicion.INICIAL)),
                 boton("Vaciar", lambda: self._cargar_borrador(posicion.escribir({}, "w")))),
            self.pruebas, fila(self.campo_fen, boton("Cargar", self._cargar_fen)),
            self.op_turno, texto("Derechos de enroque", "seccion"),
            fila(self.enroques["K"], self.enroques["Q"]), fila(self.enroques["k"], self.enroques["q"]),
            fila(texto("Captura al paso", "seccion"), self.al_paso),
            boton("Confirmar posición", self._confirmar, True))

    def _entrada(self):
        """Cuadro para escribir la jugada."""
        campo = QLineEdit()
        campo.setPlaceholderText("Jugada: e2e4, Cf3, O-O")

        def enviar():
            if self.p.puede_mover() and self.p.jugar(campo.text().strip()):
                campo.clear()
        campo.returnPressed.connect(enviar)
        return fila(campo, boton("Mover", enviar))

    def _controles_asistente(self):
        return columna(texto("Dos personas", "titulo"), self._entrada(),
                       fila(boton("Saltar turno", self.p.saltar_turno), boton("Partida nueva", self.p.iniciar)))

    def _controles_juego(self):
        nivel = Opciones(OPCIONES_NIVEL, self.p.nivel_rival)
        nivel.cambiado.connect(lambda v: self._ajustar("nivel_rival", v))
        bando = Opciones([("Jugar con blancas", "w"), ("Jugar con negras", "b")], "w")
        bando.cambiado.connect(lambda v: self._ajustar("humano", v))
        self.juego_ajustes = columna(texto("Nivel del rival", "seccion"), nivel, bando,
                                     boton("Empezar partida", self.p.iniciar, True))
        self.b_terminar = boton("Terminar partida", self.p.detener)
        self.juego_partida = columna(self._entrada(), self.b_terminar,
                                     boton("Elegir otro nivel", self.p.configurar))
        return columna(texto("Jugar contra el sistema", "titulo"), self.juego_ajustes, self.juego_partida)

    def _controles_demo(self):
        self.demo_niveles = {}
        for bando in "wb":
            self.demo_niveles[bando] = Opciones(OPCIONES_NIVEL, self.p.niveles[bando])
            self.demo_niveles[bando].cambiado.connect(lambda v, b=bando: self._nivel_demo(b, v))
        self.l_intervalo = texto("Intervalo entre jugadas: 1.0 s", "seccion")
        velocidad = QSlider(Qt.Orientation.Horizontal)
        velocidad.setMinimumHeight(26)
        velocidad.setRange(2, 50)
        velocidad.setValue(10)
        velocidad.valueChanged.connect(self._cambiar_intervalo)
        self.b_iniciar = boton("Iniciar demostración", self.p.iniciar, True)
        self.b_pausa = boton("Pausar", self._pausa, True)
        self.b_detener = boton("Detener", self.p.detener)
        self.b_niveles = boton("Cambiar niveles", self.p.configurar)
        return columna(
            texto("El sistema juega solo", "titulo"),
            texto("Nivel de las blancas", "seccion"), self.demo_niveles["w"],
            texto("Nivel de las negras", "seccion"), self.demo_niveles["b"],
            self.l_intervalo, velocidad,
            fila(self.b_iniciar, self.b_pausa, self.b_detener, self.b_niveles))

    # --------------------------------------------------------------- acciones
    def _ajustar(self, nombre, valor):
        setattr(self.p, nombre, valor)
        self.refrescar()

    def _nivel_demo(self, bando, nivel):
        self.p.niveles[bando] = nivel
        self.refrescar()

    def _cambiar_intervalo(self, v):
        self.p.intervalo = v / 10
        self.l_intervalo.setText(f"Intervalo entre jugadas: {v / 10:.1f} s")

    def _pausa(self):
        (self.p.reanudar if self.p.fase == "pausada" else self.p.pausar)()

    def _clic(self, casilla):
        if self.p.modo != "asignacion":
            self.p.tocar(casilla)
        elif self.pieza_elegida:
            self.borrador[casilla] = self.pieza_elegida
            self.refrescar()

    def _clic_derecho(self, _casilla):
        # En Asignación el clic derecho sobre una pieza la quita (señal `quitar` del tablero).
        if self.p.modo != "asignacion":
            self.p.soltar()

    def _quitar(self, casilla):
        """Asignación de tablero: borra la pieza de `casilla` (borrador o clic derecho)."""
        if self.p.modo == "asignacion":
            self.borrador.pop(casilla, None)
            self.refrescar()

    def _clic_lista(self, f, col):
        if col:
            self.p.ver(2 * f + col - self._empieza_negras())

    def _elegir_pieza(self, pieza):
        self.pieza_elegida, self.borrando = pieza, False
        for x, b in self.botones_pieza.items():
            b.setChecked(x == pieza)
        self.b_borrador.setChecked(False)
        self.refrescar()

    def _elegir_borrador(self):
        """Con el borrador, cada clic sobre una pieza la quita. Se deja eligiendo una pieza."""
        self.pieza_elegida, self.borrando = None, True
        for b in self.botones_pieza.values():
            b.setChecked(False)
        self.b_borrador.setChecked(True)
        self.refrescar()

    def _cambiar_turno(self, t):
        self.turno_borrador = t
        self.refrescar()

    def _cargar_borrador(self, fen):
        self.borrador, self.turno_borrador = posicion.leer(fen)
        partes = fen.split() + ["-", "-"]
        self.op_turno.poner(self.turno_borrador)
        for k, c in self.enroques.items():
            c.setChecked(k in partes[2])
        self.al_paso.setText("" if partes[3] == "-" else partes[3])
        self.refrescar()

    def _elegir_prueba(self, indice):
        """Lleva la posición de prueba al tablero y deja elegido su nivel en la pestaña Análisis."""
        if indice <= 0:
            return
        prueba = POSICIONES[indice - 1]
        self.campo_fen.setText(prueba.fen)
        self.analisis.nivel.poner(prueba.nivel)
        self._cargar_fen()

    def _cargar_fen(self):
        """Pone en el tablero el FEN escrito. Falta presionar Confirmar posición."""
        fen = " ".join(self.campo_fen.text().split())
        try:
            self._cargar_borrador(fen)
        except ValueError as e:
            self._mostrar_aviso(str(e), True)
            return
        self._mostrar_aviso("Posición cargada. Revisala y presioná Confirmar posición.", False)

    def _confirmar(self):
        enroque = "".join(k for k, c in self.enroques.items() if c.isChecked())
        self.p.asignar(posicion.escribir(self.borrador, self.turno_borrador, enroque,
                                         self.al_paso.text().strip().lower()))

    def _mostrar_aviso(self, mensaje, error):
        self._aviso = (mensaje, error)
        self._mostrar_estado()

    # -------------------------------------------------------------- refrescar
    def _mostrar_estado(self):
        titulo, detalle = self.p.estado()
        mensaje, error = self._aviso
        self.titulo.setText(titulo)
        self.detalle.setText(mensaje or detalle)
        self.detalle.setStyleSheet(f"font-size: 16px; color: {'#FF8A8D' if error else T.SUAVE};")

    def refrescar(self):
        """Actualiza toda la ventana según el estado de la partida."""
        p = self.p
        editando, terminada = p.modo == "asignacion", p.fase == "terminada"
        piezas, turno = (self.borrador, self.turno_borrador) if editando else posicion.leer(p.fen)
        jaque = None if editando else p.jaque()
        ultima = p.jugadas[p.vista - 1] if p.vista else None
        girado = p.modo == "juego" and p.humano == "b"
        self.tablero.mostrar(piezas, p.marcas, p.seleccion, jaque,
                             (ultima[:2], ultima[2:4]) if ultima else None, girado,
                             editando=editando, borrando=self.borrando)
        self.matriz.mostrar(piezas, p.marcas, p.seleccion, jaque)
        self._mostrar_estado()

        for franja, bando in ((self.abajo, "b" if girado else "w"), (self.arriba, "w" if girado else "b")):
            quien = ""
            if p.es_del_sistema(bando):
                nivel = p.niveles[bando] if p.modo == "demo" else p.nivel_rival
                quien = f"Sistema, nivel {NIVELES[nivel]}"
            elif p.modo == "juego":
                quien = "Vos"
            franja.mostrar(bando, quien, turno == bando and not terminada)

        for modo, grupo in self.grupos.items():
            grupo.setVisible(modo == p.modo)
        self.pestanas.setVisible(not editando)
        lista = p.fase == "lista"
        self.juego_ajustes.setVisible(lista)
        self.juego_partida.setVisible(not lista)
        self.b_terminar.setVisible(not terminada)
        for op in self.demo_niveles.values():
            op.setEnabled(lista)
        self.b_iniciar.setVisible(lista)
        self.b_pausa.setVisible(p.fase in ("jugando", "pausada"))
        self.b_pausa.setText("Reanudar" if p.fase == "pausada" else "Pausar")
        self.b_detener.setVisible(p.fase in ("jugando", "pausada"))
        self.b_niveles.setVisible(terminada)
        self._llenar_lista()

    def _empieza_negras(self):
        return posicion.leer(self.p.historial[0])[1] == "b"

    def _llenar_lista(self):
        p, salto = self.p, self._empieza_negras()
        self.tabla.clearContents()
        self.tabla.setRowCount((len(p.jugadas) + salto + 1) // 2)
        for i in range(self.tabla.rowCount()):
            self.tabla.setItem(i, 0, QTableWidgetItem(f"{i + 1}."))
        for n, jugada in enumerate(p.jugadas, 1):
            celda = QTableWidgetItem(jugada)
            if p.fase == "terminada" and n == p.vista:
                celda.setBackground(T.color("#3A4A57"))
            self.tabla.setItem((n + salto - 1) // 2, (n + salto - 1) % 2 + 1, celda)
        if p.jugadas:
            self.tabla.scrollToItem(self.tabla.item(max(0, p.vista + salto - 1) // 2, 0))
        self.ayuda_lista.setText("Todavía no hay jugadas." if not p.jugadas else
                                 "Elegí una jugada para verla, o usá las flechas." if p.fase == "terminada" else
                                 f"Van {len(p.jugadas)}.")
