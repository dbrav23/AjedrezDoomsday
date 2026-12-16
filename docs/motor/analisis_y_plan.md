# Motor de reglas y decisión (rol 5): análisis y plan de trabajo

Proyecto MT-7003, Verano 2026-2027. Responsable del rol: Dimas.
Documento base para el Avance 1 (lunes 21-dic-2026) y para la bitácora.

Convención para los datos numéricos de este documento:
**[medido]** con instrumento, fecha y condiciones; **[fuente]** con documento;
**[calculado]** con la ecuación; **[supuesto]** con justificación; **[pendiente]** si aún no
hay un origen confiable.

---

## 1. Qué tiene que hacer el motor (requisitos trazados al enunciado)

| Requisito | Sección del enunciado | Puntos de la rúbrica (XI) |
|---|---|---|
| Validar jugadas de las 6 piezas; rechazar las que dejan al rey propio en jaque | IV | Modo Asistente 6 + Jugadas especiales 1 |
| Enroque corto y largo, al paso solo en el turno inmediato, promoción con elección | IV | Jugadas especiales 3 |
| Mate, ahogado y triple repetición (contando la posición inicial, con al paso **legal**) | IV | Jugadas especiales 1 |
| Posición personalizada con turno, enroques y al paso | III | Asignación de tablero 3 |
| Destinos rojo/verde/amarillo con motivo del error y señal de jugada especial; Saltar turno | III | Modo Asistente 7 |
| Nivel Básico: ≥1 semijugada, material y capturas | V | 3 |
| Nivel Medio: ≥2 semijugadas, mejor respuesta rival, amenazas y material | V | 5 |
| Nivel Avanzado: ≥3 semijugadas, combinaciones, seguridad del rey, movilidad, control | V | 7 |
| Una variante termina en mate o tablas: ahí concluye su análisis | V | (condición de los 3 niveles) |
| La interfaz responde durante el cálculo Avanzado (paralelismo); pausa conserva posición y turno | VII, X | Paralelismo 5, Modo Demo 2 |
| Mostrar las variantes analizadas y explicar la elección | X | condición de los 3 niveles |

Las filas de la rúbrica que dependen directamente del motor suman 30 de los 70 puntos de la
entrega funcional [calculado: Asistente 7 + Asignación 3 + Jugadas especiales 5 + Básico 3 +
Medio 5 + Avanzado 7 = 30]. Además comparte con la interfaz Paralelismo (5) y Modo Demo (10).
Es el subsistema con más peso de la rúbrica.

## 2. Lenguajes: C++ para el motor, Python para el resto

La sección VII del enunciado pide no mezclar C/C++ y Python, pero **el profesor autorizó al
grupo combinarlos** (lo informó Dimas el 16-dic-2026; conviene dejarlo registrado en la
bitácora con fecha y, si es posible, por escrito). Reparto acordado:

- **C++ (este repositorio, `motor/`):** reglas, estado de la partida y algoritmos de
  decisión. Es la parte que más cálculo hace, y en C++ es más rápida.
- **Python:** interfaz gráfica, comunicación con el microcontrolador y control de las
  modalidades.

**Cómo se conectan.** Se compila el motor como un **módulo de Python** con pybind11
(`python/ajedrez_py.cpp`). Desde Python se usa como cualquier biblioteca:

```python
import ajedrez
partida = ajedrez.Partida()
partida.jugar("e2", "e4")
```

| Alternativa | Ventaja | Desventaja | Decisión |
|---|---|---|---|
| Módulo pybind11 (`import ajedrez`) | Llamadas directas y rápidas (el Asistente consulta 64 destinos al instante); una sola fuente de reglas | Hay que compilar el módulo en la Pi | **Elegida** |
| Proceso aparte con protocolo de texto (estilo UCI) por stdin/stdout | Aísla por completo el motor | Hay que definir y depurar otro protocolo; el Asistente necesitaría muchos mensajes | Descartada |
| Reimplementar las reglas en Python | Sin compilar | Dos versiones de las reglas que pueden contradecirse | Descartada |

Regla para el grupo: **Python no reimplementa ninguna regla**. Para saber si una jugada es
legal, qué color pintar o si la partida terminó, se pregunta al motor.

## 3. Arquitectura del motor

```
            ┌──────────────────────────── Raspberry Pi ────────────────────────────┐
            │                                                                        │
 ratón /    │  Hilo GUI (Python) ──jugada──►  Partida (C++: estado, historial, fin)  │
 teclado ──►│      ▲   │                          │ copia de la posición            │
            │      │   └─ pedir jugada ──►  Hilo MOTOR (Python threading → C++,     │
            │      │                        GIL liberado): buscar(pos, nivel, detener)│
            │      └──── resultado ◄──────────────┘  Resultado + variantes          │
            │      │                                                                 │
            │      └─ ordenar tablero ──►  Hilo COMUNICACIÓN (Python) ──► micro      │
            │                 ◄── confirmación ──┘                                   │
            └────────────────────────────────────────────────────────────────────────┘
```

Módulos (carpeta `motor/`):

| Módulo | Estado | Responsabilidad |
|---|---|---|
| `tipos`, `movimiento` | hecho | Casillas, piezas, colores, notación `e2e4` |
| `posicion` | hecho | Estado completo, FEN con validación, ataques, aplicar jugada |
| `generador` | hecho | Jugadas pseudo-legales y legales, perft |
| `repeticion` | hecho | Clave Zobrist para la triple repetición |
| `partida` | hecho | Historial, mate, ahogado, triple repetición, Saltar turno |
| `asistente` | hecho | Rojo/verde/amarillo, motivo del error, jugada especial |
| `evaluacion` | Avance 2–3 | Términos de evaluación por nivel, con desglose |
| `busqueda` | Avance 2–3 | Negamax con poda alfa-beta, cancelación, traza de variantes |

Además, `python/` contiene el módulo de Python `ajedrez` (hecho), que expone `Posicion`,
`Partida`, el Asistente y `perft`.

La biblioteca `ajedrez_motor` **no depende de la interfaz ni del puerto serie**: se compila y
se prueba sola en cualquier PC (Windows, Linux) y en la Pi.

## 4. Representación del estado

### 4.1 Tablero: arreglo de 64 casillas ("mailbox")

Se comparan tres opciones habituales:

| Opción | Ventaja | Desventaja | Decisión |
|---|---|---|---|
| Arreglo 8×8 / 64 casillas | Se lee igual que un tablero; fácil de explicar y depurar | Más lenta que bitboards | **Elegida** |
| 0x88 (arreglo de 128) | Detecta salirse del tablero con una máscara | Índices menos intuitivos | Descartada |
| Bitboards (12 enteros de 64 bits) | La más rápida | Difícil de explicar en la defensa | Descartada |

Justificación: el enunciado pide profundidad mínima 3 y que **cualquier integrante explique
el sistema**. La velocidad del arreglo alcanza de sobra (sección 4.4).

Convención: `casilla = fila × 8 + columna`, con a1 = 0, h1 = 7, a8 = 56, h8 = 63. Subir una
fila es sumar 8; moverse a la derecha es sumar 1. La función `desplazar(c, dc, df)` devuelve
`SIN_CASILLA` si el movimiento se sale del tablero, así ninguna pieza "da la vuelta" del
borde h al borde a.

### 4.2 Qué guarda una posición

Exactamente lo que la sección IV exige comparar para la repetición, más los contadores FEN:

| Campo | Para qué sirve |
|---|---|
| 64 casillas (tipo + bando) | Ubicación de las piezas |
| Turno | Quién mueve |
| Derechos de enroque (4 bits: K, Q, k, q) | Se pierden al mover el rey o la torre, o al capturar la torre en su esquina |
| Casilla de al paso | La casilla "saltada" por el último doble paso; caduca en la jugada siguiente |
| Semijugadas sin captura ni peón, número de jugada | Solo para el FEN (no se usan en reglas del proyecto) |

### 4.3 Copiar y aplicar

`Posicion::aplicar(m)` devuelve una posición **nueva** y no modifica la actual. Ventajas:

1. No hace falta "deshacer" jugadas, que es la fuente más común de errores.
2. Para el paralelismo es ideal: el hilo del motor trabaja sobre **su propia copia**; la
   interfaz puede seguir leyendo la posición de la partida sin candados (mutex).

Costo: copiar 64 casillas + 5 campos por nodo. A profundidad 3 es despreciable (4.4).

### 4.4 ¿Alcanza la velocidad?

- **[medido]** `ajedrez_cli perft 5` desde la posición inicial: 4 865 609 hojas en 0,30 s.
  Instrumento: reloj `std::chrono::steady_clock` del propio programa. Condiciones:
  contenedor Linux, Intel Xeon 2,1 GHz (4 vCPU), g++ 13.3, compilación Release (`-O3`),
  16-dic-2026. **No es la Raspberry Pi.**
- **[calculado]** Generaciones de jugadas legales en ese perft = nodos internos de
  profundidad 0 a 4 = 1 + 20 + 400 + 8 902 + 197 281 = 206 604 [fuente de los conteos:
  valores de perft publicados en chessprogramming.org/Perft_Results, que nuestro generador
  reproduce]. Velocidad = 206 604 / 0,30 s ≈ 0,69 × 10⁶ generaciones/s.
- **[supuesto]** Factor de ramificación medio b ≈ 35 jugadas legales por posición en el medio
  juego. Shannon (1950) estimó unas 30; se toma 35 para quedar del lado conservador.
  Pendiente medirlo con nuestro generador sobre partidas reales.
- **[calculado]** Minimax a profundidad 3 sin poda: b³ = 35³ = 42 875 hojas. Si cada hoja
  genera sus jugadas legales (para detectar mate/ahogado y medir movilidad):
  ≈ 42 875 + 35² + 35 + 1 ≈ 44 100 generaciones → 44 100 / 0,69 × 10⁶ ≈ 0,064 s en el
  contenedor. Alfa-beta lo reduce todavía más.
- **[pendiente]** El mismo perft en la Raspberry Pi 5 del grupo
  (`./build/herramientas/ajedrez_cli perft 5`). Se espera que sea más lenta que el
  contenedor, pero el margen es de más de un orden de magnitud.

**Consecuencia importante:** a profundidad 3 fija el nivel Avanzado terminaría en
décimas de segundo, y el profesor quiere *pausar durante el cálculo Avanzado* (sección X).
Propuesta: el Avanzado usa **profundización iterativa** (3, 4, 5…) hasta agotar un presupuesto
de tiempo configurable (por ejemplo 2–3 s) [supuesto: valor a ajustar con el grupo para que
la demo sea visible sin aburrir]. Siempre completa al menos 3 semijugadas; si se cancela,
devuelve la última iteración completa. Así el paralelismo se ve y el nivel juega mejor.

## 5. Reglas: los detalles finos que ya cubre el código

| Regla | Cómo se resolvió | Prueba |
|---|---|---|
| Jugada que deja al rey en jaque | Se genera pseudo-legal, se aplica "en borrador" y se descarta si el rey propio queda atacado. Cubre clavadas, salir del jaque y que el rey no entre en jaque con una sola regla | `pieza_clavada_no_puede_salir_de_la_linea`, `en_jaque_solo_hay_respuestas_al_jaque` |
| Enroque | Derecho vigente, casillas entre rey y torre vacías, el rey no está en jaque, no pasa ni cae en casilla atacada. En el largo, b1 debe estar vacía pero **puede** estar atacada | `no_se_enroca_a_traves_de_casilla_atacada` |
| Pérdida de enroque | Si algo sale o llega a e1/a1/h1 (o e8/a8/h8) se borran los derechos que correspondan; así también se pierde si **capturan** la torre | `capturar_una_torre_quita_el_enroque_del_rival` |
| Al paso | La casilla se marca tras un doble paso y se borra en la jugada siguiente; el peón capturado se retira de la casilla de al lado, no del destino | `captura_al_paso_retira_el_peon_correcto`, `al_paso_solo_en_el_turno_inmediato` |
| Promoción | Se generan 4 jugadas (D, T, A, C). `Partida::jugar` rechaza una promoción sin pieza elegida: la interfaz debe preguntar | `promocion_exige_elegir_pieza` |
| Triple repetición | Clave Zobrist por posición; el historial empieza con la posición inicial. La columna de al paso entra en la clave **solo si la captura al paso es legal** | `triple_repeticion_cuenta_la_posicion_inicial`, `repeticion_ignora_al_paso_que_dejaria_al_rey_en_jaque` |
| Saltar turno | Cambia el turno, anula el al paso y reinicia el historial. Se rechaza si el bando en turno está en jaque (la posición resultante sería ilegal) | `saltar_turno_*` |
| FEN personalizado | Se valida: 8×8, un rey por bando, sin peones en filas 1/8, enroques coherentes con rey y torre en su casilla, al paso coherente con un doble paso, el bando sin turno no puede estar en jaque | `fen_invalidos_se_rechazan_con_motivo` |

**Verificación del generador (perft).** Se cuentan todas las secuencias legales hasta cierta
profundidad en 6 posiciones de referencia y se comparan con los valores publicados
[fuente: chessprogramming.org/Perft_Results]. Las pruebas automáticas llegan a profundidad
3–4; a mano se verificó además profundidad 4–5 **[medido, 16-dic-2026, mismo contenedor]**:

| Posición | Profundidad | Esperado | Obtenido |
|---|---:|---:|---:|
| Inicial | 5 | 4 865 609 | 4 865 609 |
| Kiwipete | 4 | 4 085 603 | 4 085 603 |
| Posición 3 | 5 | 674 624 | 674 624 |
| Posición 4 | 4 | 422 333 | 422 333 |
| Posición 5 | 4 | 2 103 487 | 2 103 487 |
| Posición 6 | 4 | 3 894 594 | 3 894 594 |

No se implementan (el enunciado no las pide): regla de 50 jugadas y material insuficiente.
Ver preguntas abiertas (sección 10).

## 6. Algoritmo de decisión

### 6.1 Minimax y negamax (la intuición)

Cada nodo del árbol es una posición; cada rama, una jugada legal. En las hojas se evalúa la
posición con un número (positivo = bueno para quien mueve). Hacia arriba:

- en mis turnos tomo el **máximo** (elijo lo mejor para mí),
- en los del rival, el **mínimo** (supongo que responde lo mejor para él).

**Negamax** es lo mismo escrito en una sola función: como lo bueno para uno es malo para el
otro, `valor(nodo) = max sobre jugadas de ( −valor(hijo) )`.

### 6.2 Poda alfa-beta

Alfa-beta devuelve **exactamente la misma jugada y el mismo valor** que minimax, pero deja de
explorar una rama en cuanto demuestra que no puede cambiar la decisión. Ejemplo: si ya
tengo una jugada que vale +3 y en otra el rival tiene una respuesta que me deja en −1, no hace
falta ver sus demás respuestas: esa jugada ya es peor que +3.

Para que la **traza** sea explicable: en la raíz se busca **cada jugada propia con ventana
completa**, así cada alternativa tiene su valor exacto y se puede mostrar la tabla
"jugada → valor → variante principal". Dentro del árbol sí se poda. El costo extra es pequeño
a estas profundidades.

### 6.3 Nodos terminales y valor de mate

En cada nodo, **antes** de evaluar, se generan las jugadas legales:

- sin jugadas y en jaque → mate: valor `−(MATE − ply)`, donde `ply` es la distancia a la raíz.
  Restar `ply` hace que el motor prefiera el mate más rápido y retrase el propio;
- sin jugadas y sin jaque → ahogado: 0;
- posición repetida por tercera vez (historial de la partida + camino de la búsqueda) → 0.

Esto también aplica en la **hoja** (profundidad 0): un mate en dos son 3 semijugadas
(blancas, negras, blancas), y el mate se reconoce porque en la hoja el rival no tiene jugadas.

### 6.4 Los tres niveles

| Nivel | Profundidad | Evaluación en la hoja | Qué demuestra ante el profesor |
|---|---|---|---|
| **Básico** | 1 semijugada | Material | Elige capturar la dama desprotegida y compara su balance con otra jugada |
| **Medio** | 2 semijugadas | Material + amenazas (piezas atacadas por una de menor valor o sin defensa) | Rechaza la captura "envenenada": tras la respuesta rival el balance es negativo |
| **Avanzado** | ≥3 semijugadas (iterativa con tiempo) | Material + amenazas + seguridad del rey + movilidad + control del tablero | Encuentra el mate en dos y detecta combinaciones |

Valores de material: P = 100, C = 320, A = 330, T = 500, D = 900 centipeones
[fuente: función de evaluación simplificada de T. Michniewski, chessprogramming.org;
proporcional a la escala clásica 1-3-3-5-9 de Shannon, 1950]. El rey no tiene valor de
material (el mate se trata aparte).

Términos del Avanzado (pesos **[pendiente]**: se ajustan con partidas motor contra motor):

| Término | Qué mide (intuición) | Cálculo propuesto |
|---|---|---|
| Seguridad del rey | Un rey sin peones delante y con piezas rivales cerca está en peligro | Peones propios en las 3 casillas frente al rey; casillas vecinas al rey atacadas por el rival |
| Movilidad | Piezas con más jugadas disponibles son más útiles | (jugadas pseudo-legales propias − rivales) × peso |
| Control del tablero | Dominar el centro y el campo rival restringe al rival | Casillas atacadas, con bono en d4, e4, d5, e5 |
| Combinación | Sacrificar material para ganar más después | Se marca en la traza cuando el balance inmediato de la primera jugada es negativo pero el valor de la variante es positivo |

**Ordenamiento de jugadas:** capturas primero, de la víctima más valiosa con el atacante
menos valioso (MVV-LVA). No cambia el resultado; solo hace que alfa-beta pode más.

**Determinismo:** misma posición + mismo nivel → misma jugada (desempate por orden de
generación). Facilita repetir la prueba del Modo Demo "invirtiendo los bandos".

### 6.5 Cancelación y paralelismo

- La interfaz (Python) lanza la búsqueda en un `threading.Thread` y le pasa una **copia** de
  la posición y del historial, más un objeto `ajedrez.Detener` (por dentro, un
  `std::atomic<bool>`).
- **El GIL.** En Python solo un hilo a la vez ejecuta código Python (el "candado global del
  intérprete"). Si la búsqueda en C++ se quedara con ese candado, la interfaz se congelaría
  aunque estuviera en otro hilo. Por eso la función del módulo **suelta el GIL mientras
  calcula en C++** (`py::gil_scoped_release`): el cálculo corre de verdad en paralelo con la
  interfaz. No hace falta `multiprocessing`.
  - **[medido]** Prueba `test_perft_libera_el_gil` (16-dic-2026, contenedor Linux x86,
    Python 3.12): mientras `perft(5)` calculaba en un hilo, el hilo principal de Python dio
    350 vueltas de su ciclo. Si el GIL no se soltara, daría 1.
- La búsqueda revisa `detener` en cada nodo (una lectura atómica es muy barata). Si está
  activo, sale de inmediato y marca el resultado como cancelado.
- **Pausar** (Modo Demo): `detener.activar()`; la partida no cambia porque el motor nunca la
  tocó. **Reanudar**: se vuelve a lanzar la búsqueda; por el determinismo, sale la misma
  jugada. **Detener**: igual que pausar, pero se termina la demostración.
- El hilo del motor deja el resultado en una `queue.Queue`; la interfaz la revisa desde su
  propio hilo (en Tkinter con `after`, en PySide6 con una señal) y aplica la jugada solo
  después de la confirmación del microcontrolador.

### 6.6 Trazabilidad: "mostrar las variantes analizadas"

La búsqueda devuelve, además de la jugada, una tabla por alternativa de la raíz:

```cpp
struct DesgloseEvaluacion {        // centipeones, desde el punto de vista del motor
    int material, amenazas, seguridadRey, movilidad, control;
};
struct VarianteAnalizada {
    Movimiento jugada;                     // alternativa de la raíz
    int valor;                             // valor exacto (ventana completa en la raíz)
    std::vector<Movimiento> lineaPrincipal;// respuesta esperada del rival, réplica propia…
    DesgloseEvaluacion hoja;               // por qué vale lo que vale
    int balanceInmediato;                  // material tras la primera jugada
    bool combinacion;                      // balanceInmediato < 0 y valor > 0
    std::string final;                     // "mate", "ahogado", "repetición" o vacío
};
struct ResultadoBusqueda {
    Movimiento mejor;
    int valor, profundidadAlcanzada;
    std::uint64_t nodos;
    double segundos;
    bool cancelada;
    std::vector<VarianteAnalizada> alternativas;  // ordenadas de mejor a peor
};
ResultadoBusqueda buscar(const Posicion& pos, const std::vector<ClaveRepeticion>& historial,
                         Nivel nivel, const std::atomic<bool>& detener);
```

La interfaz muestra esa tabla en un panel y la guarda en un archivo de texto por partida.
Ejemplo de lo que vería el profesor en la prueba del nivel Medio:

```
Nivel Medio, profundidad 2, 812 nodos, 0,004 s
  1. Cc3-d5     +40   ... Ae7-d6        material 0, amenazas +40
  2. Dd1xd7    -800   ... Td8xd7        material -800 (+100 -900)    ← captura envenenada
```
(valores ilustrativos [supuesto], no medidos).

## 7. Interfaz del motor hacia el resto del grupo (ya disponible en Python)

```python
import ajedrez

partida = ajedrez.Partida()                                   # posición inicial
try:                                                          # Asignación de tablero
    partida = ajedrez.Partida(ajedrez.Posicion.desde_fen(texto_fen))
except ValueError as error:
    mostrar_error(str(error))                                 # motivo legible

destinos = ajedrez.clasificar_destinos(partida.posicion, "e2")  # {"a1": ..., "h8": ...}
# destinos["e4"].tipo: TipoDestino.INVALIDO (rojo) / MOVIMIENTO (verde) / CAPTURA (amarillo)
# destinos["e4"].especial: ENROQUE_CORTO, ENROQUE_LARGO, AL_PASO, PROMOCION
# destinos["e4"].motivo: texto para explicar el error

jugada = partida.jugar("e7", "e8", ajedrez.TipoPieza.DAMA)   # o partida.jugar("e2e4")
if jugada:                                                    # None si es ilegal
    enviar_al_microcontrolador(jugada)    # jugada.captura, .enroque, .al_paso, .promocion
if partida.terminada():
    anunciar(ajedrez.descripcion_estado(partida.estado), partida.ganador)
partida.saltar_turno()                                        # botón del Modo Asistente
```

Las mismas funciones existen en C++ (`ajedrez::Partida`, `ajedrez::clasificarDestinos`,
etc.) para las pruebas y la consola.

Nota para el rol de comunicación: con las banderas de la jugada (`captura`, `enroque`,
`al_paso`, `promocion`) se sabe qué casillas cambian: en el enroque cambian 4 casillas y en
el al paso 3.

## 8. Plan de trabajo del rol 5

| Fecha (avance) | Entregable del rol 5 | Estado |
|---|---|---|
| **Lun 21-dic** (Avance 1: arquitectura, interfaz, planificación) | Estado, FEN, generador legal, fin de partida, asistente y pruebas (perft); módulo de Python `ajedrez`. Este documento: arquitectura del motor, hilos, esquema de los 3 niveles, API para la interfaz. Entrada en la bitácora | Código hecho el 16-dic; falta presentar y medir en la Pi |
| 22-dic → **lun 4-ene** (Avance 2: microcontrolador y hardware del grupo) | `evaluacion` (material, amenazas) con desglose; `busqueda` negamax alfa-beta con `detener`; traza de variantes; niveles Básico y Medio jugando en `ajedrez_cli`; pruebas con las posiciones de la rúbrica (dama desprotegida, captura envenenada) | Pendiente. Ojo: 23-dic al 3-ene no hay lecciones; reservar días concretos |
| 5-ene → **mié 13-ene** (Avance 3: tablero y algoritmos) | Nivel Avanzado (seguridad del rey, movilidad, control, combinaciones); profundización iterativa con tiempo; prueba automática de mate en 2; diagramas de flujo de cada nivel; función `buscar` expuesta a Python con GIL liberado y `Detener`; motor en un hilo dentro de la interfaz (con el rol de interfaz) | Pendiente |
| 14-ene → **mié 20-ene** (Avance 4: demostración integrada) | Bucle del Modo Demo (9 combinaciones, intervalo entre jugadas, pausar/reanudar/detener); torneo motor contra motor (Avanzado debe ganarle a Básico en la mayoría de partidas); tiempos medidos en la Pi; pruebas de integración | Pendiente |
| 21-ene → **lun 1-feb** (entrega e informe IEEE) | Ajuste de pesos; panel de variantes en la interfaz; sección del motor en el informe (comparación de alternativas, justificación, resultados); ensayar la explicación con todo el grupo | Pendiente |

Criterio de "hecho" de cada entrega: compila sin advertencias, `ctest` pasa en la PC y en la
Pi, y hay una entrada en la bitácora con fecha, decisión y evidencia.

## 9. Cómo compilar y probar

```bash
# En Raspberry Pi OS: sudo apt install cmake g++ python3-dev pybind11-dev
cmake -S . -B build -DAJEDREZ_PYTHON=ON
cmake --build build -j
ctest --test-dir build --output-on-failure        # pruebas de C++ y de Python
PYTHONPATH=build/python python3 -c "import ajedrez; print(ajedrez.Posicion.inicial())"
./build/herramientas/ajedrez_cli perft 5          # verificación + velocidad
./build/herramientas/ajedrez_cli movs "<FEN>"     # jugadas legales de una posición
./build/herramientas/ajedrez_cli partida          # jugar en consola (e2e4, e7e8q…)
```

Sin `-DAJEDREZ_PYTHON=ON` se compila solo la parte C++ (útil en Windows si no se tiene
Python de desarrollo). Si pybind11 no está instalado, CMake lo descarga de GitHub.

## 10. Preguntas abiertas (para el grupo o el profesor)

1. **Regla de 50 jugadas y material insuficiente.** El enunciado solo exige ahogado y
   triple repetición. ¿Se declaran también automáticamente? Propuesta: no, para ceñirse al
   enunciado.
2. **Tiempo del nivel Avanzado.** ¿Presupuesto de 2–3 s con profundización iterativa (para
   que la pausa durante el cálculo sea visible)? Hay que acordarlo con quien hace la interfaz.
3. **Saltar turno estando en jaque.** El motor lo rechaza. ¿La interfaz lo deshabilita o
   muestra el motivo?
4. **Biblioteca gráfica de Python.** Tkinter (viene con Python), PySide6 (Qt) o pygame.
   Cualquiera sirve con el módulo `ajedrez`; lo decide quien hace la interfaz.
5. **Autorización para combinar C++ y Python.** Pedirla por escrito (correo o TecDigital) y
   anotarla en la bitácora, porque contradice el texto de la sección VII.
