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
(`enlace_python/ajedrez_py.cpp`). Desde Python se usa como cualquier biblioteca:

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
| `asistente` | hecho | Rojo/verde/amarillo, motivo del error, jugada especial, casillas a marcar al tocar una pieza |
| `notacion` | hecho | Notación algebraica en español para la interfaz: `Cf3`, `O-O`, `e8=D`, `Dh4#` |
| `evaluacion` | hecho | Criterios por nivel (material, amenazas, seguridad del rey, movilidad, control, desarrollo), con desglose |
| `busqueda` | hecho | Negamax con poda alfa-beta y quiescencia, cancelación (`Detener`), traza de variantes |

Además, `enlace_python/` contiene el módulo de Python `ajedrez`, que expone todo lo anterior
(`Posicion`, `Partida`, Asistente, notación, evaluación y `buscar`), y `interfaz_grafica/` es la
interfaz gráfica del grupo (PySide6), conectada al motor por `interfaz_grafica/conexion_motor.py` (sección 7.1).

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
  (`./build/consola/ajedrez_cli perft 5`). Se espera que sea más lenta que el
  contenedor, pero el margen es de más de un orden de magnitud.

**Tiempos reales de la búsqueda.** La estimación anterior solo contaba generaciones de
jugadas. La búsqueda real hace más trabajo por hoja: la evaluación del Avanzado genera las
jugadas de ambos bandos (movilidad) y consulta 128 veces si una casilla está atacada
(control), y la quiescencia sigue las capturas más allá de la profundidad 3.

- **[medido]** Siete partidas completas motor contra motor desde la posición inicial
  (`ajedrez_cli demo <nivel_blancas> <nivel_negras>`: las seis combinaciones de niveles
  distintos con ambos colores, más Avanzado contra Avanzado), tiempo por decisión con
  `std::chrono::steady_clock`. 16-dic-2026, mismo contenedor (no es la Pi), con la
  evaluación ya ajustada (desarrollo de piezas y movilidad por tipo de pieza, sección 6.4):

| Nivel | Decisiones | Media | Mediana | Percentil 95 | Máximo |
|---|---:|---:|---:|---:|---:|
| Básico | 76 | 0,0001 s | 0,0001 s | 0,0002 s | 0,0002 s |
| Medio | 99 | 0,004 s | 0,004 s | 0,008 s | 0,010 s |
| Avanzado | 164 | 0,35 s | 0,26 s | 1,07 s | 1,94 s |

  (Primera medición, antes del ajuste: Avanzado con 101 decisiones, mediana 0,26 s y
  máximo 2,85 s.)

- **[pendiente]** Repetir en la Raspberry Pi 5: `./build/consola/ajedrez_cli demo
  avanzado avanzado 40`. Si el máximo resulta demasiado largo para la demo, hay dos perillas
  sin tocar el código: `profundidad_maxima`/`tiempo_maximo_ms` en `buscar` (para pensar más) y,
  para pensar menos, optimizar la evaluación (sección 10).

**Consecuencia:** el Avanzado a profundidad 3 **fija** ya tarda de centésimas de segundo a
casi dos segundos, así que la pausa durante el cálculo se puede mostrar. Por eso se dejó la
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
| **Avanzado** | 3 semijugadas + capturas en las hojas (quiescencia) | Material + amenazas + seguridad del rey + movilidad + control del tablero + desarrollo de piezas | `Te8+ Txe8 Txe8#`: mate en dos, marcado como combinación — `avanzado_resuelve_mate_en_dos` |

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
| Movilidad | Piezas con más jugadas disponibles son más útiles | Σ (jugadas pseudo-legales de cada pieza × peso de su tipo), propias − rivales | Caballo y alfil 4 cp, torre 2 cp, dama 1 cp por jugada; peón y rey 0 |
| Control del tablero | Dominar el centro y el campo rival restringe al rival | Casillas atacadas por cada bando, con peso por zona | d4/e4/d5/e5: 6; resto de c3–f6: 2; campo rival: +1 |
| Desarrollo de piezas | En la apertura conviene sacar caballos y alfiles, enrocar y no sacar la dama antes de tiempo | Caballo en b1/g1 (b8/g8) o alfil en c1/f1 (c8/f8): −15 c/u. Dama fuera de d1 (d8) con ≥ 2 piezas menores sin sacar: −25. Rey enrocado (fila inicial, columna a–c o g–h): +20. Rey en el centro sin derechos de enroque, o fuera de la fila inicial: −20. Solo en apertura y medio juego: piezas sin contar peones ni reyes, de ambos bandos sumadas, ≥ 4000 cp | −15, −25, +20, −20 |

**Por qué la movilidad pesa distinto por pieza.** Con 4 cp por jugada para todas las
piezas, la dama (hasta 27 jugadas) dominaba el término: sacarla a h5 en la jugada 2 daba
≈ +60 cp de movilidad, más que el castigo de desarrollo. Un caballo o un alfil, en cambio,
gana mucho valor relativo al salir (de 2 a 8 jugadas). Con los pesos por tipo, el Avanzado
pasó de abrir `1. e3 … 2. Dh5` a jugar `Cc3, d4, Cf3, …` y enrocar hacia la jugada 5 o 6
**[medido, partidas del torneo de abajo]**.

**Umbral de 4000 cp [supuesto, con su cálculo]:** piezas iniciales sin peones ni rey =
2·320 + 2·330 + 2·500 + 900 = 3200 cp por bando, 6400 cp entre ambos. El término deja de
aplicar cuando se han cambiado más de 6400 − 4000 = 2400 cp, por ejemplo las dos damas y un
caballo por bando (1800 + 640 = 2440 cp; quedan 3960 cp), porque en el final el rey debe
salir al centro y ya no tiene sentido premiar el enroque.

**Quiescencia (solo Avanzado).** Al llegar a la profundidad 3 no se evalúa a mitad de un
intercambio: se siguen solo capturas y promociones (todas las jugadas si hay jaque) hasta que
la posición quede tranquila, con un máximo de 8 semijugadas extra [supuesto]. El bando en
turno puede "plantarse" con la evaluación estática. Poda delta: se descarta una captura si ni
ganando la pieza (más 200 cp de margen [supuesto]) se alcanza el mejor valor ya asegurado.

**Combinación.** En la traza se marca una variante como combinación cuando **entrega** al
menos un peón de material y termina ganando material (≥ +100 cp) o dando mate. Desde el
18-dic, "entrega" es estricta: el rival captura la pieza que el bando que decide **acaba de
mover** (casilla de destino de la semijugada anterior) y el balance queda al menos 100 cp por
debajo del que había antes de moverla. Antes bastaba con perder material en cualquier punto
de la línea, y eso marcaba como combinación `1.Te7 Txb2 2.Dxc7#` (el rival toma un peón de b2
que no se entregó a propósito). `Te8+ Txe8 Txe8#` sigue siendo combinación (entrega 500 cp).

**Ordenamiento de jugadas:** capturas primero, de la víctima más valiosa con el atacante
menos valioso (MVV-LVA). No cambia el resultado; solo hace que alfa-beta pode más.

**Determinismo y desempates:** misma posición + mismo nivel → misma jugada. Si varias
alternativas tienen el mismo valor, se desempata con un número pseudoaleatorio calculado a
partir de la posición y de la jugada: es reproducible, pero varía entre posiciones (evita
que el Modo Demo juegue siempre la primera jugada de la lista).

**Torneo entre niveles [medido, 16-dic-2026, contenedor]:** en las seis partidas (cada par
de niveles distintos, con ambos colores, desde la posición inicial) **ganó siempre el nivel
más alto, por jaque mate**. Se repitió tras agregar el desarrollo y la movilidad por pieza,
con el mismo resultado (6 de 6); Avanzado contra Avanzado terminó en mate de las negras en
92 semijugadas.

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
| `entrega` | Material entregado a propósito (≤ 0; ver "Combinación" en 6.4) |
| `combinacion` | Entrega material y lo recupera con ganancia o mate |
| `final` | `"mate"`, `"ahogado"`, `"triple repetición"` o vacío |

Además, desde el nivel Medio, `resultado.defensas` trae **todas** las respuestas del rival a
la jugada elegida, cada una con la réplica propia que encontró la búsqueda (mismos campos;
`linea_san` = elegida, defensa, réplica…). Se calculan con la misma profundidad que la
decisión, con ventana completa en cada defensa, así que la primera (la mejor para el rival)
vale exactamente lo mismo que la jugada elegida: es una comprobación del minimax que se
verifica en las pruebas. Es lo que pide la rúbrica del Avanzado: "explicar la primera
jugada, las defensas posibles y la réplica que da mate". Sus posiciones no se suman a
`nodos`, porque no forman parte de la decisión. Costo **[medido, 18-dic-2026, contenedor
x86]**: en cinco posiciones (inicial, tres de apertura o medio juego y una de prueba), el
Avanzado tardó de 0,086 s a 0,826 s en decidir, y las defensas más el armado de la
explicación agregaron de 0,009 s a 0,073 s (de 9 % a 27 % más); en el Medio, 0,001 s.

`resultado.por_que()` resume la decisión en pocas frases: compara con la siguiente
alternativa; en el Básico, el material inmediato frente a la mejor otra captura; en el
Medio y el Avanzado, la respuesta prevista del rival y las capturas descartadas porque el
beneficio se pierde en la línea; en un mate, cuántas defensas tiene el rival y si es una
combinación. `ajedrez.texto_valor(v)` da "+720 cp" o "mate en 2".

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
control del tablero, desarrollo de piezas; sigue las capturas en las hojas)
Elegida: Te8+ (mate en 2)
  1. Te8+  [mate en 2]  Te8+ Txe8 Txe8#  | ... | termina en mate | COMBINACIÓN (entrega -500)
  2. Te5  [+561 cp]  Te5 f6 Td5  | material +500, movilidad +28, control +33
```

Con la explicación y las defensas (salidas reales de `ajedrez_cli analizar`, 18-dic-2026,
posiciones de la sección 6.7; se recortaron líneas):

```
Nivel Medio (2 semijugadas; criterios: material, amenazas)
Elegida: Dxg5 (+500 cp)
Por qué: Se eligió Dxg5 (+500 cp) porque es la de mayor valor entre las 31 jugadas legales
analizadas. La siguiente, De1, vale +170 cp. Respuesta prevista del rival: a6; balance de
material al final de la línea: +330 cp. Se descartó Dxd8+ (-230 cp): gana +500 cp de
inmediato, pero tras Axd8 el balance de material queda en -400 cp. Se descartó Cxg5
(-400 cp): gana +330 cp de inmediato, pero tras Txd2 el balance de material queda en -570 cp.
  5. Dxd8+  [-230 cp]  Dxd8+ Axd8  | material -230 | balance inmediato +500
  6. Cxg5  [-400 cp]  Cxg5 Txd2  | material -400 | balance inmediato +330

Nivel Avanzado (...)
Elegida: Te7 (mate en 2)
Por qué: Te7 fuerza mate en 2: Te7 Txb2 Dxc7#. El rival tiene 17 respuestas legales y todas
terminan en mate (ver las defensas). Se descartó Axb6 (+1540 cp): gana +500 cp de inmediato,
pero tras axb6 Te8+ Rd7 el balance de material queda en +170 cp. (...)
Defensas del rival a Te7 (respuesta; réplica propia; valor):
  1. Txb2  Dxc7#  [mate en 2] | termina en mate
  8. c6  Dh8#  [mate en 2] | termina en mate
  11. Rb8  Dh8#  [mate en 2] | termina en mate
```

### 6.7 Posiciones de prueba para la demostración

El profesor traerá posiciones desconocidas (sección X del enunciado). Para ensayar la
explicación hay dos posiciones por nivel, una sencilla y una "de partida", en
`interfaz_grafica/interfaz/posiciones_prueba.py`. Se cargan en **Asignación de tablero**
(lista "Posiciones de prueba…") y se prueban en `motor/pruebas/prueba_busqueda.cpp` y en
`interfaz_grafica/pruebas/test_analisis.py`. Juegan siempre las blancas.

| Posición | FEN | Básico | Medio | Avanzado | Qué se explica |
|---|---|---|---|---|---|
| Básico: dama desprotegida (sencilla) | `4k3/p7/8/3q4/8/4N3/8/R3K3 w - - 0 1` | Cxd5 | Cxd5 | Cxd5 | Cxd5 gana +900 cp; Txa7, +100 cp |
| Básico: dama desprotegida en la apertura | `r1b1kb1r/ppp2ppp/8/3qn3/3P4/2N2N2/PPP2PPP/R1BQKB1R w KQkq - 0 7` | Cxd5 | Cxd5 | Cxd5 | Cxd5 (+900) frente a dxe5 o Cxe5 (+320): la diferencia de valor en el Básico es exactamente 580 cp de material |
| Medio: peón envenenado (sencilla) | `4k3/2p5/3p4/8/8/8/8/3QK3 w - - 0 1` | Dxd6 | Dg4 | Dg4 | Dxd6 gana +100, pero tras cxd6 queda en -800 |
| Medio: torre defendida y alfil suelto | `3r2k1/pp3ppp/2n5/6b1/8/2P2N1P/PP1Q1PP1/6K1 w - - 0 1` | Dxd8+ | Dxg5 | Dxg5 | Dxd8+ Axd8 deja -400; Cxg5 Txd2 pierde la dama; Dxg5 gana el alfil y salva la dama |
| Avanzado: mate en dos con entrega de torre | `r5k1/5ppp/8/8/8/8/4RPPP/4R1K1 w - - 0 1` | Td1 | Td1 | Te8+ | 1.Te8+ Txe8 (única defensa) 2.Txe8#; combinación (entrega 500 cp) |
| Avanzado: mate en dos con jugada tranquila | `2k5/ppp5/1r6/4R3/8/2Q5/PPP2B2/2K5 w - - 0 1` | Axb6 | Axb6 | Te7 | 1.Te7 amenaza Dxc7#; 17 defensas, todas con mate: Dxc7# o, si se tapa c7 o el rey va a b8, Dh8# |

**Verificación externa de los mates [medido, 18-dic-2026, contenedor, python-chess 2.0.0
usado solo como árbitro fuera del repositorio, sin agregarlo como dependencia]:** por fuerza
bruta, ninguna de las dos posiciones de Avanzado tiene mate en 1, y la única jugada que fuerza
mate en 2 es la que elige el motor (`Te8+` y `Te7`). Para `Te7`, las 17 respuestas legales
de las negras tienen al menos un mate en 1, y coinciden con las del motor (por ejemplo
`c6 → Dh8#`, `Rb8 → Te8#` o `Dh8#`). La posición de `Te7` salió de un generador de
posiciones al azar filtrado por el propio motor y confirmado con python-chess.

**Guion para la demostración:**
1. Asignación de tablero → elegir la posición en la lista (o pegar el FEN del profesor y
   presionar Cargar) → Confirmar posición.
2. Modo Asistente (nadie juega solo) → pestaña **Análisis**.
3. Elegir el nivel y presionar **Analizar esta posición**. No se juega nada; se puede repetir
   con los tres niveles para comparar. **Ver en grande** abre todas las alternativas y
   defensas en una ventana aparte, para el proyector.
4. Leer "Elegida" y "Por qué"; señalar en la tabla la línea esperada (Medio: el intercambio;
   Avanzado: las defensas y la réplica que da mate).

En el Modo Juego y el Modo Demo la pestaña se llena sola con el análisis de cada jugada del
sistema.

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

### 7.1 Conexión con la interfaz gráfica (PySide6)

La interfaz del grupo (`interfaz_grafica/`, en Qt con PySide6) pide cinco funciones en
`interfaz_grafica/conexion_motor.py`. Ahora las cinco llaman al motor en C++; ninguna regla está en Python:

| Función de la interfaz | Qué hace con el motor |
|---|---|
| `destinos(fen, casilla)` | `destinos_para_marcar`: jugadas legales en verde/amarillo y, en rojo, lo que la pieza alcanzaría pero no vale (pieza propia, rey en jaque, clavada, enroque prohibido). Agrega "Enroque", "Al paso" o "Corona" |
| `mover(fen, jugada)` | `leer_jugada` + `Posicion.aplicar`; si es ilegal, `ValueError` con el motivo del Asistente |
| `jaque(fen)` | Casilla del rey en jaque (morado) o `None` |
| `resultado(historial)` | Mate, ahogado o triple repetición, con `clave_repeticion` (compara piezas, turno, enroques y al paso legal, no los contadores) |
| `elegir(fen, nivel)` | `buscar(posicion, nivel, historial)` con el historial de la partida, para que las variantes vean la repetición; guarda el análisis |
| `analizar(fen, nivel, historial)` (extra, 18-dic) | Lo mismo que `elegir`, pero devuelve un `Analisis` (datos de Python, sin objetos de C++) con la jugada, el porqué, las alternativas y las defensas. Lo usan la partida (en su hilo de cálculo) y la pestaña Análisis |

Funciones extra (la interfaz las usa solo si existen): `traducir` (acepta `Cf3`, `O-O`,
`exd5` además de `e2e4`), `validar` (Asignación de tablero: rechaza posiciones imposibles) y
`ultimo_analisis()` (texto de las variantes). La pestaña **Análisis** (`interfaz/analisis.py`,
18-dic) muestra el `Analisis` de cada jugada del sistema y tiene el botón "Analizar esta
posición", que calcula en un hilo aparte sin jugar (sección 6.7).

Cambios hechos al código del grupo, todos pequeños: `jugar` traduce la notación antes de
validar el formato; `asignar` valida la posición; Saltar turno se rechaza con el rey en
jaque y se explica el motivo; el cuadro de texto ya no pasa todo a minúsculas (rompía `Cf3`).

**Instalación:** desde la raíz del repositorio, `python -m pip install .` compila el motor y
lo instala como módulo `ajedrez` (necesita CMake y un compilador de C++; en Windows, Visual
Studio Build Tools). Después, `python interfaz_grafica/main.py`.

**Pruebas de la interfaz [medido, 16-dic-2026, contenedor, Qt sin pantalla]:**
`interfaz_grafica/pruebas/test_interfaz.py` maneja la ventana real (clics en casillas, cuadro de
texto, botones) y comprueba: colores del peón, enroque corto y largo de ambos bandos, enroque
rechazado por casilla atacada y por derecho perdido, captura, al paso y su caducidad,
coronación con pregunta de pieza, pieza clavada, rey a casilla atacada, pieza propia, entrada
en notación algebraica, mate del loco, ahogado, triple repetición, Saltar turno, Asignación
inválida, Modo Juego en Avanzado y Modo Demo 3 contra 1 hasta el mate. 20 de 20 pasan.
Desde el 18-dic, `interfaz_grafica/pruebas/test_analisis.py` agrega 13 pruebas: las seis
posiciones de la sección 6.7 en cada nivel, la explicación de cada nivel, cargar una
posición de prueba o un FEN (con al paso), un FEN mal escrito, comparar niveles sin jugar,
las 17 defensas en la pestaña, el análisis después de una jugada del sistema y la ventana
respondiendo mientras el Avanzado analiza. 33 de 33 pasan **[medido, 18-dic-2026, contenedor
Linux, Python 3.13, PySide6 6.12.1]**.
Durante un cálculo del Avanzado de 0,64 s, un temporizador de Qt de 10 ms se disparó 64 de
64 veces: la ventana no se congela.

Nota para el rol de comunicación: con las banderas de la jugada (`captura`, `enroque`,
`al_paso`, `promocion`) se sabe qué casillas cambian: en el enroque cambian 4 casillas y en
el al paso 3.

## 8. Plan de trabajo del rol 5

| Fecha (avance) | Entregable del rol 5 | Estado |
|---|---|---|
| **Lun 21-dic** (Avance 1: arquitectura, interfaz, planificación) | Reglas, estado, FEN, asistente, notación, evaluación, búsqueda de los 3 niveles, módulo de Python, pruebas. Presentar: arquitectura (sección 3), hilos (6.5), esquema de los niveles (6.4) y la API para la interfaz (7). Entrada en la bitácora | Código hecho el 16-dic (adelantado). Falta: presentar, medir en la Pi y anotar la autorización C++ + Python |
| 22-dic → **lun 4-ene** (Avance 2: microcontrolador y hardware del grupo) | Integrar `buscar` en la interfaz de Python (hilo + `Detener` + cola), panel de Análisis; medir tiempos en la Pi 5; primer ajuste de pesos con torneos | Conexión con la interfaz gráfica y primer ajuste de pesos hechos el 16-dic (sección 7.1). Pestaña Análisis y posiciones de prueba hechas el 18-dic (6.6, 6.7). Falta: medir en la Pi 5. Ojo: 23-dic al 3-ene no hay lecciones; reservar días concretos |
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
PYTHONPATH=build/enlace_python python3 -c "import ajedrez; print(ajedrez.Posicion.inicial())"
./build/consola/ajedrez_cli perft 5          # verificación + velocidad
./build/consola/ajedrez_cli movs "<FEN>"     # jugadas legales de una posición
./build/consola/ajedrez_cli partida          # jugar en consola (e4, Cf3, O-O, e2e4…)
./build/consola/ajedrez_cli analizar avanzado "<FEN>"   # cómo decide el motor
./build/consola/ajedrez_cli demo avanzado basico        # Modo Demo en consola
```

Sin `-DAJEDREZ_PYTHON=ON` se compila solo la parte C++ (útil en Windows si no se tiene
Python de desarrollo). Si pybind11 no está instalado, CMake lo descarga de GitHub.

Para usar la interfaz basta instalar el módulo con pip (compila con CMake por debajo):

```bash
python -m pip install .                                 # desde la raíz del repositorio
python -m pip install -r interfaz_grafica/requirements.txt       # PySide6
python interfaz_grafica/main.py
python -m unittest discover -s interfaz_grafica/pruebas          # pruebas de la interfaz
```

## 10. Preguntas abiertas (para el grupo o el profesor)

1. **Regla de 50 jugadas y material insuficiente.** El enunciado solo exige ahogado y
   triple repetición. ¿Se declaran también automáticamente? Propuesta: no, para ceñirse al
   enunciado.
2. **Tiempo del nivel Avanzado.** Con profundidad 3 fija tarda 0,26 s de mediana y hasta
   1,94 s en el contenedor (sección 4.4). Si en la Pi resulta muy lento: optimizar la evaluación (contar
   jugadas sin crear listas, tabla de transposición). Si resulta muy rápido para mostrar la
   pausa: usar `profundidad_maxima` y `tiempo_maximo_ms`.
3. ~~**Aperturas raras.**~~ Resuelto el 16-dic: término de desarrollo de piezas y movilidad
   con peso por tipo de pieza (sección 6.4). Falta confirmarlo con más partidas.
4. ~~**Saltar turno estando en jaque.**~~ La interfaz ahora muestra el motivo y no salta.
5. **Biblioteca gráfica: PySide6 (decidido por el grupo).** En PyPI (consultado el
   16-dic-2026), las ruedas de PySide6-Essentials para la Pi (aarch64) piden glibc ≥ 2.31
   hasta la 6.8.0.2 y glibc ≥ 2.39 desde la 6.8.1. Raspberry Pi OS Bookworm trae glibc 2.36
   [pendiente: confirmar con `ldd --version` en la Pi], así que ahí pip instalará la 6.8.0.2,
   que cumple `requirements.txt` (≥ 6.8). Las 20 pruebas de la interfaz pasan también con
   esa versión **[medido, contenedor x86]**. Falta probarlo en la Pi.
6. **Autorización para combinar C++ y Python.** Pedirla por escrito (correo o TecDigital) y
   anotarla en la bitácora, porque contradice el texto de la sección VII.
7. ~~**Pestaña Análisis.**~~ Resuelto el 18-dic: la interfaz tiene la pestaña, con las
   alternativas, las defensas y el porqué (secciones 6.6 y 6.7).
