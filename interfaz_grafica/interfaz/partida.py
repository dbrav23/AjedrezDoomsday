"""Lleva la partida: recibe los clics, consulta al motor y avisa a la ventana."""
import re
import threading
import time

from PySide6.QtCore import QObject, QTimer, Signal

import conexion_motor as motor  # puente con el motor en C++ (conexion_motor.py)
from . import posicion

NIVELES = {1: "Básico", 2: "Medio", 3: "Avanzado"}
BANDO = {"w": "blancas", "b": "negras"}


class Partida(QObject):
    cambio = Signal()                    # volver a dibujar
    aviso = Signal(str, bool)            # mensaje, ¿es error?
    movida = Signal(str, str)            # animar de una casilla a otra
    promocion = Signal(str, str)         # preguntar qué pieza corona
    analizado = Signal(object)           # cómo decidió el sistema (motor.Analisis), para la pestaña Análisis
    _respuesta = Signal(int, object, str, object)

    def __init__(self):
        super().__init__()
        self.modo = "asignacion"         # asignacion, asistente, juego o demo
        self.fase = "lista"              # lista, jugando, pausada o terminada
        self.base = posicion.INICIAL     # posición elegida en Asignación
        self.nivel_rival = 2
        self.niveles = {"w": 1, "b": 3}  # Modo Demo
        self.humano = "w"
        self.intervalo = 1.0
        self._calculo = 0                # identifica el último pedido al motor
        self._respuesta.connect(self._recibir)
        self._cargar(self.base, "lista")

    # ------------------------------------------------------------- consultas
    @property
    def fen(self):
        """Posición que se muestra. En el repaso puede ser una anterior."""
        return self.historial[self.vista]

    @property
    def turno(self):
        return posicion.leer(self.fen)[1]

    def es_del_sistema(self, bando):
        return self.modo == "demo" or (self.modo == "juego" and bando != self.humano)

    def puede_mover(self):
        if self.fase != "jugando" or self.modo not in ("asistente", "juego"):
            return False
        return self.sin_motor or not self.es_del_sistema(self.turno)

    def jaque(self):
        return self._pedir(motor.jaque, self.fen)

    def estado(self):
        """Título y detalle para la parte de arriba de la ventana."""
        turno = f"Mueven las {BANDO[self.turno]}"
        if self.modo == "asignacion":
            return "Asignación de tablero", "Prepará la posición y confirmala."
        if self.fase == "terminada":
            if self.vista != len(self.jugadas):
                return "Repaso de la partida", f"Jugada {self.vista} de {len(self.jugadas)}"
            return "Partida terminada", self.resultado
        if self.fase == "lista":
            return ("Modo Juego" if self.modo == "juego" else "Modo Demo"), "Elegí los ajustes para empezar."
        if self.fase == "pausada":
            return "En pausa", turno
        if self.calculando:
            return turno, "El motor está calculando…"
        return turno, "Elegí una pieza o escribí la jugada."

    # --------------------------------------------------------------- jugadas
    def tocar(self, casilla):
        """Primer clic: elige la pieza. Segundo clic: elige el destino."""
        if not self.puede_mover():
            return
        piezas, turno = posicion.leer(self.fen)
        pieza = piezas.get(casilla)
        propia = pieza and pieza.isupper() == (turno == "w")
        if casilla == self.seleccion:
            self.soltar()
        elif propia:
            self.aviso.emit("", False)
            self.seleccion = casilla
            self.marcas = self._pedir(motor.destinos, self.fen, casilla) or {}
            self.cambio.emit()
        elif self.seleccion is None:
            self.aviso.emit(f"Es el turno de las {BANDO[turno]}." if pieza
                            else "Elegí primero una pieza.", False)
        elif (piezas[self.seleccion] in "Pp" and casilla[1] in "18"
              and not self.marcas.get(casilla, "").startswith("invalido")):
            self.promocion.emit(self.seleccion, casilla)
        else:
            self.jugar(self.seleccion + casilla)

    def jugar(self, jugada):
        """Le pasa la jugada al motor y la registra si la acepta."""
        try:
            if hasattr(motor, "traducir"):          # acepta "Cf3", "O-O", "exd5"...
                jugada = motor.traducir(self.fen, str(jugada))
            if not re.fullmatch(r"([a-h][1-8]){2}[qrbn]?", str(jugada)):
                raise ValueError("Escribí la jugada así: e2e4.")
            if jugada[:2] not in posicion.leer(self.fen)[0]:
                raise ValueError(f"No hay ninguna pieza en {jugada[:2]}.")
            nueva = motor.mover(self.fen, jugada)
            if not nueva:
                raise ValueError("motor.mover no devolvió una posición.")
            posicion.leer(nueva)
        except ValueError as e:
            destino = str(jugada)[2:4]
            if re.fullmatch(r"[a-h][1-8]", destino):  # solo se marca si es una casilla real
                self.marcas = {**self.marcas, destino: "error"}
            self.aviso.emit(str(e), True)
            self.cambio.emit()
            return False
        except Exception as e:
            self._error(motor.mover, e)
            return False
        self.historial.append(nueva)
        self.jugadas.append(jugada)
        self.vista += 1
        self.seleccion, self.marcas = None, {}
        self._ultima = time.monotonic()
        self.aviso.emit("", False)
        self.movida.emit(jugada[:2], jugada[2:4])
        fin = self._pedir(motor.resultado, list(self.historial))
        if fin:
            self.fase, self.resultado = "terminada", fin
        self.cambio.emit()
        self._seguir()
        return True

    def soltar(self):
        self.seleccion, self.marcas = None, {}
        self.cambio.emit()

    def ver(self, n):
        """Repaso: muestra la posición después de `n` jugadas."""
        if self.fase == "terminada":
            self.vista = max(0, min(len(self.jugadas), n))
            self.cambio.emit()

    # ------------------------------------------------------- turno del sistema
    def _seguir(self):
        if self.fase != "jugando" or self.sin_motor or not self.es_del_sistema(self.turno):
            return
        if self._guardada:
            jugada, self._guardada = self._guardada, None
            self._al_terminar_intervalo(jugada)
            return
        if self.calculando:
            return
        self._calculo += 1
        self.calculando = True
        nivel = self.niveles[self.turno] if self.modo == "demo" else self.nivel_rival
        threading.Thread(target=self._calcular, args=(self._calculo, self.fen, nivel), daemon=True).start()
        self.cambio.emit()

    def _calcular(self, numero, fen, nivel):
        # Corre en otro hilo. La respuesta vuelve a la ventana con una señal.
        try:
            if hasattr(motor, "analizar"):   # jugada y variantes analizadas
                analisis = motor.analizar(fen, nivel)
                self._respuesta.emit(numero, analisis.jugada, "", analisis)
            else:
                self._respuesta.emit(numero, motor.elegir(fen, nivel), "", None)
        except Exception as e:
            self._respuesta.emit(numero, None, f"Error en motor.elegir: {e}", None)

    def _recibir(self, numero, jugada, error, analisis):
        if numero != self._calculo:
            return                       # respuesta de una partida anterior
        self.calculando = False
        if analisis is not None:
            self.analizado.emit(analisis)
        if jugada is None:
            self._falta_motor(error)
        elif self.fase == "pausada":
            self._guardada = jugada      # se juega al reanudar
        else:
            self._al_terminar_intervalo(jugada)
        self.cambio.emit()

    def _al_terminar_intervalo(self, jugada):
        espera = self.intervalo if self.modo == "demo" else 0.3
        falta = max(0, espera - (time.monotonic() - self._ultima))
        numero = self._calculo

        def soltar():
            if numero != self._calculo:
                return
            if self.fase == "pausada":
                self._guardada = jugada
            elif self.fase == "jugando" and not self.jugar(jugada):
                # El motor propuso una jugada que no vale: se detiene para revisarlo.
                if self.modo == "demo":
                    self.fase = "pausada"
                else:
                    self.sin_motor = True
                self.cambio.emit()
        QTimer.singleShot(int(falta * 1000), soltar)

    def _falta_motor(self, error):
        if self.modo == "demo":
            self.fase = "pausada"
            self.aviso.emit(error or "Falta programar motor.elegir para que el sistema juegue.", True)
        else:
            self.sin_motor = True
            self.aviso.emit(error or "Falta programar motor.elegir. Por ahora movés los dos bandos.", True)

    # ------------------------------------------------------- modos y botones
    def _cargar(self, fen, fase):
        self._calculo += 1               # descarta cálculos pendientes
        self.historial, self.jugadas, self.vista = [fen], [], 0
        self.seleccion, self.marcas = None, {}
        self.fase, self.resultado = fase, ""
        self.calculando, self.sin_motor, self._guardada = False, False, None
        self._ultima = 0.0
        self.aviso.emit("", False)
        self.cambio.emit()
        self._seguir()

    def cambiar_modo(self, modo):
        self.modo = modo
        self._cargar(self.base, "jugando" if modo == "asistente" else "lista")

    def asignar(self, fen):
        if hasattr(motor, "validar"):               # el motor revisa la posición personalizada
            try:
                motor.validar(fen)
            except Exception as e:
                self.aviso.emit(str(e), True)
                return
        self.base = fen
        self._cargar(fen, "lista")
        self.aviso.emit("Posición confirmada.", False)

    def iniciar(self):
        self._cargar(self.base, "jugando")

    def configurar(self):
        self._cargar(self.base, "lista")

    def pausar(self):
        self.fase = "pausada"
        self.cambio.emit()

    def reanudar(self):
        self.fase = "jugando"
        self.aviso.emit("", False)
        self.cambio.emit()
        self._seguir()

    def detener(self):
        self._calculo += 1
        self.calculando = False
        self.seleccion, self.marcas = None, {}
        self.fase, self.resultado = "terminada", "Detenida por el usuario."
        self.aviso.emit("", False)
        self.cambio.emit()

    def saltar_turno(self):
        if self._pedir(motor.jaque, self.fen):
            # Si se cede el turno con el rey en jaque, el rival podría "capturarlo".
            self.aviso.emit("No se puede saltar el turno con el rey en jaque.", True)
            return
        piezas, turno = posicion.leer(self.fen)
        enroque = (self.fen.split() + ["-"])[2]
        self._cargar(posicion.escribir(piezas, "b" if turno == "w" else "w", enroque), "jugando")

    # ----------------------------------------------------------- uso del motor
    def _pedir(self, funcion, *datos):
        """Llama al motor sin que un error suyo cierre la ventana."""
        try:
            return funcion(*datos)
        except Exception as e:
            self._error(funcion, e)
            return None

    def _error(self, funcion, e):
        self.aviso.emit(f"Error en motor.{funcion.__name__}: {type(e).__name__}: {e}", True)
