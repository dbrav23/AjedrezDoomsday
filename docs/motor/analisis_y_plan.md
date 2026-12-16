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
| `notacion` | hecho | Notación algebraica en español para la interfaz: `Cf3`, `O-O`, `e8=D`, `Dh4#` |
| `evaluacion` | hecho | Criterios por nivel (material, amenazas, seguridad del rey, movilidad, control), con desglose |
| `busqueda` | hecho | Negamax con poda alfa-beta y quiescencia, cancelación (`Detener`), traza de variantes |

Además, `python/` contiene el módulo de Python `ajedrez`, que expone todo lo anterior
(`Posicion`, `Partida`, Asistente, notación, evaluación y `buscar`).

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

**Tiempos reales de la búsqueda.** La estimación anterior solo contaba generaciones de
jugadas. La búsqueda real hace más trabajo por hoja: la evaluación del Avanzado genera las
jugadas de ambos bandos (movilidad) y consulta 128 veces si una casilla está atacada
(control), y la quiescencia sigue las capturas más allá de la profundidad 3.

- **[medido]** Seis partidas completas motor contra motor desde la posición inicial
  (`ajedrez_cli demo <nivel_blancas> <nivel_negras>`, todas las combinaciones de niveles
  distintos con ambos colores), tiempo por decisión con `std::chrono::steady_clock`.
  16-dic-2026, mismo contenedor (no es la Pi):

| Nivel | Decisiones | Media | Mediana | Percentil 95 | Máximo |
|---|---:|---:|---:|---:|---:|
| Básico | 59 | 0,0001 s | | | 0,0003 s |
| Medio | 145 | 0,003 s | | | 0,012 s |
| Avanzado | 101 | 0,43 s | 0,26 s | 1,30 s | 2,85 s |

- **[pendiente]** Repetir en la Raspberry Pi 5: `./build/herramientas/ajedrez_cli demo
  avanzado avanzado 40`. Si el máximo resulta demasiado largo para la demo, hay dos perillas
  sin tocar el código: `profundidad_maxima`/`tiempo_maximo_ms` en `buscar` (para pensar más) y,
  para pensar menos, optimizar la evaluación (sección 10).

**Consecuencia:** el Avanzado a profundidad 3 **fija** ya tarda de décimas de segundo a
unos segundos, así que la pausa durante el cálculo se puede mostrar. Por eso se dejó la
profundidad fija (resultado **determinista**: misma posición, misma jugada) y la
profundización iterativa con límite de tiempo queda como opción.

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

Si la mejor jugada da un mate que llega dentro de las semijugadas ya revisadas por completo
(por ejemplo, mate en 1 encontrado a profundidad 1), la búsqueda se detiene: es el mate más
corto posible y la variante concluye allí (sección V del enunciado).

### 6.4 Los tres niveles

| Nivel | Profundidad | Evaluación en la hoja | Qué demuestra ante el profesor (prueba automática) |
|---|---|---|---|
| **Básico** | 1 semijugada | Material | Elige `Cxd5` (gana la dama, +900) frente a `Txa7` (+100) — `basico_captura_la_dama_desprotegida` |
| **Medio** | 2 semijugadas | Material + amenazas | Rechaza `Dxd6`, que el Básico sí juega: tras `cxd6` pierde la dama — `medio_rechaza_la_captura_envenenada` |
| **Avanzado** | 3 semijugadas + capturas en las hojas (quiescencia) | Material + amenazas + seguridad del rey + movilidad + control del tablero | `Te8+ Txe8 Txe8#`: mate en dos, marcado como combinación — `avanzado_resuelve_mate_en_dos` |

Valores de material: P = 100, C = 320, A = 330, T = 500, D = 900 centipeones
[fuente: función de evaluación simplificada de T. Michniewski, chessprogramming.org;
proporcional a la escala clásica 1-3-3-5-9 de Shannon, 1950]. El rey no tiene valor de
material (el mate se trata aparte).

**Amenazas (Medio y Avanzado).** Para cada pieza atacada se calcula lo que el rival
ganaría al capturarla: su valor completo si no tiene defensa, o la diferencia con el atacante
más barato si este vale menos (un peón que ataca a un caballo defendido gana 320 − 100 = 220).
Le toca mover al bando en turno, que puede:
a) ejecutar su mejor amenaza, aceptando que el rival ejecute la suya, o
b) salvar su pieza más amenazada; si el rival amenaza dos (horquilla), pierde la segunda.
Se toma la mejor opción y se cuenta **a la mitad**, porque la búsqueda no la verificó.

Pesos del Avanzado (**[supuesto]**: valores iniciales; se ajustan con partidas motor contra
motor y se registran en la bitácora; están en `motor/src/evaluacion.cpp`):

| Término | Qué mide (intuición) | Cálculo | Peso |
|---|---|---|---|
| Seguridad del rey | Un rey sin peones delante y con casillas vecinas atacadas está en peligro | Peón propio justo delante (o dos filas delante) en las 3 columnas del rey; casillas alrededor del rey atacadas por el rival. Solo si el rival tiene dama o ≥ 1300 cp en piezas | +12 / +6 por peón; −8 por casilla |
| Movilidad | Piezas con más jugadas disponibles son más útiles | (jugadas pseudo-legales propias − rivales) × peso | 4 cp por jugada |
| Control del tablero | Dominar el centro y el campo rival restringe al rival | Casillas atacadas por cada bando, con peso por zona | d4/e4/d5/e5: 6; resto de c3–f6: 2; campo rival: +1 |

**Quiescencia (solo Avanzado).** Al llegar a la profundidad 3 no se evalúa a mitad de un
intercambio: se siguen solo capturas y promociones (todas las jugadas si hay jaque) hasta que
la posición quede tranquila, con un máximo de 8 semijugadas extra [supuesto]. El bando en
turno puede "plantarse" con la evaluación estática. Poda delta: se descarta una captura si ni
ganando la pieza (más 200 cp de margen [supuesto]) se alcanza el mejor valor ya asegurado.

**Combinación.** En la traza se marca una variante como combinación cuando entrega al
menos un peón de material en algún punto de la línea y termina ganando material (≥ +100 cp)
o dando mate.

**Ordenamiento de jugadas:** capturas primero, de la víctima más valiosa con el atacante
menos valioso (MVV-LVA). No cambia el resultado; solo hace que alfa-beta pode más.

**Determinismo y desempates:** misma posición + mismo nivel → misma jugada. Si varias
alternativas tienen el mismo valor, se desempata con un número pseudoaleatorio calculado a
partir de la posición y de la jugada: es reproducible, pero varía entre posiciones (evita
que el Modo Demo juegue siempre la primera jugada de la lista).

**Torneo entre niveles [medido, 16-dic-2026, contenedor]:** en las seis partidas (cada par
de niveles distintos, con ambos colores, desde la posición inicial) **ganó siempre el nivel
más alto, por jaque mate**.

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

`buscar` devuelve, además de la jugada, **todas** las alternativas de la raíz con su valor
exacto (cada una se busca con ventana completa), ordenadas de mejor a peor:

| Campo (Python) | Qué es |
|---|---|
| `san`, `valor` | La jugada y su valor en centipeones para el bando que decide (o mate en N) |
| `linea_san` | Línea esperada: la jugada, la mejor respuesta del rival, la réplica propia… |
| `hoja` | Desglose de la evaluación al final de la línea: material, amenazas, rey, movilidad, control |
| `balance_inmediato` | Material ganado con la propia jugada |
| `material_minimo`, `material_final` | Peor balance a lo largo de la línea y balance al final |
| `combinacion` | Entrega material y lo recupera con ganancia o mate |
| `final` | `"mate"`, `"ahogado"`, `"triple repetición"` o vacío |

`resultado.explicacion()` arma el texto para la pestaña **Análisis**. Salidas reales de
`ajedrez_cli analizar` (16-dic-2026):

```
Nivel Básico (1 semijugada; criterios: material)
Elegida: Cxd5 (+720 cp)
  1. Cxd5  [+720 cp]  Cxd5  | material +720 | balance inmediato +900
  2. Txa7  [-80 cp]  Txa7  | material -80 | balance inmediato +100

Nivel Medio (2 semijugadas; criterios: material, amenazas)
Elegida: Dg4 (+700 cp)
  1. Dg4  [+700 cp]  Dg4 d5  | material +700
  ...
  19. Dxd6  [-100 cp]  Dxd6 cxd6  | material -100 | balance inmediato +100

Nivel Avanzado (3 semijugadas; criterios: material, amenazas, seguridad del rey, movilidad,
control del tablero; sigue las capturas en las hojas)
Elegida: Te8+ (mate en 2)
  1. Te8+  [mate en 2]  Te8+ Txe8 Txe8#  | ... | termina en mate | COMBINACIÓN (entrega -500)
  2. Te5  [+589 cp]  Te5 f6 Td5  | material +500, movilidad +56, control +33
```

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
partida.jugar("Cf3")                       # lo que escribe el usuario: "Cf3", "O-O", "e2e4"
partida.jugadas_san                        # ["e4", "e5", "Cf3", ...] para la pestaña Jugadas
partida.posicion.rey(ajedrez.Color.BLANCO) # casilla a pintar de morado si está en jaque
ajedrez.material_blancas_menos_negras(partida.posicion) / 100   # marcador "+2"
```

**Jugada del motor sin congelar la interfaz** (Modo Juego y Modo Demo):

```python
import queue, threading

resultados = queue.Queue()
detener = ajedrez.Detener()

def pensar(nivel):
    detener.reiniciar()
    resultado = ajedrez.buscar(partida, nivel, detener)   # suelta el GIL mientras calcula
    resultados.put(resultado)

threading.Thread(target=pensar, args=(ajedrez.Nivel.AVANZADO,), daemon=True).start()

# Botón Pausar o Detener:  detener.activar()
# En el ciclo de la interfaz (Tkinter: root.after(50, revisar)):
#     r = resultados.get_nowait()
#     if not r.cancelada:
#         panel_analisis.mostrar(r.explicacion())
#         partida.jugar(r.mejor)  -> ordenar al microcontrolador -> esperar confirmación
# Reanudar: volver a lanzar pensar(); por el determinismo sale la misma jugada.
```

Las mismas funciones existen en C++ (`ajedrez::Partida`, `ajedrez::clasificarDestinos`,
etc.) para las pruebas y la consola.

Nota para el rol de comunicación: con las banderas de la jugada (`captura`, `enroque`,
`al_paso`, `promocion`) se sabe qué casillas cambian: en el enroque cambian 4 casillas y en
el al paso 3.

## 8. Plan de trabajo del rol 5

| Fecha (avance) | Entregable del rol 5 | Estado |
|---|---|---|
| **Lun 21-dic** (Avance 1: arquitectura, interfaz, planificación) | Reglas, estado, FEN, asistente, notación, evaluación, búsqueda de los 3 niveles, módulo de Python, pruebas. Presentar: arquitectura (sección 3), hilos (6.5), esquema de los niveles (6.4) y la API para la interfaz (7). Entrada en la bitácora | Código hecho el 16-dic (adelantado). Falta: presentar, medir en la Pi y anotar la autorización C++ + Python |
| 22-dic → **lun 4-ene** (Avance 2: microcontrolador y hardware del grupo) | Integrar `buscar` en la interfaz de Python (hilo + `Detener` + cola), panel de Análisis; medir tiempos en la Pi 5; primer ajuste de pesos con torneos | Pendiente. Ojo: 23-dic al 3-ene no hay lecciones; reservar días concretos |
| 5-ene → **mié 13-ene** (Avance 3: tablero y algoritmos) | Diagramas de flujo de cada nivel; explicar el algoritmo con las posiciones de la rúbrica; probar posiciones nuevas (el profesor traerá posiciones desconocidas) | Pendiente |
| 14-ene → **mié 20-ene** (Avance 4: demostración integrada) | Modo Demo con las 9 combinaciones (lo arma la interfaz con `buscar`); pausar/reanudar durante el Avanzado; pruebas de integración y sus resultados | Pendiente |
| 21-ene → **lun 1-feb** (entrega e informe IEEE) | Sección del motor en el informe (alternativas, justificación, resultados); ensayar la explicación con todo el grupo | Pendiente |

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
./build/herramientas/ajedrez_cli partida          # jugar en consola (e4, Cf3, O-O, e2e4…)
./build/herramientas/ajedrez_cli analizar avanzado "<FEN>"   # cómo decide el motor
./build/herramientas/ajedrez_cli demo avanzado basico        # Modo Demo en consola
```

Sin `-DAJEDREZ_PYTHON=ON` se compila solo la parte C++ (útil en Windows si no se tiene
Python de desarrollo). Si pybind11 no está instalado, CMake lo descarga de GitHub.

## 10. Preguntas abiertas (para el grupo o el profesor)

1. **Regla de 50 jugadas y material insuficiente.** El enunciado solo exige ahogado y
   triple repetición. ¿Se declaran también automáticamente? Propuesta: no, para ceñirse al
   enunciado.
2. **Tiempo del nivel Avanzado.** Con profundidad 3 fija tarda 0,26 s de mediana y hasta
   2,85 s en el contenedor. Si en la Pi resulta muy lento: optimizar la evaluación (contar
   jugadas sin crear listas, tabla de transposición). Si resulta muy rápido para mostrar la
   pausa: usar `profundidad_maxima` y `tiempo_maximo_ms`.
3. **Aperturas raras.** El Avanzado a veces saca la dama temprano (p. ej. `1. e3 … 2. Dh5`),
   porque la movilidad premia a la dama y no hay un término de desarrollo. Se puede agregar
   una tabla de valores por casilla (desarrollo de piezas) dentro de "control del tablero".
4. **Saltar turno estando en jaque.** El motor lo rechaza. ¿La interfaz lo deshabilita o
   muestra el motivo?
5. **Biblioteca gráfica de Python.** Tkinter (viene con Python), PySide6 (Qt) o pygame.
   Cualquiera sirve con el módulo `ajedrez`; lo decide quien hace la interfaz.
6. **Autorización para combinar C++ y Python.** Pedirla por escrito (correo o TecDigital) y
   anotarla en la bitácora, porque contradice el texto de la sección VII.
