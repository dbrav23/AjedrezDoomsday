// Módulo de Python "ajedrez": expone el motor C++ a la interfaz y a la comunicación en Python.
//
// La idea es que Python NO reimplemente ninguna regla: la interfaz pregunta al motor qué
// destinos son legales, juega las jugadas a través de Partida y lee el estado de fin de
// partida. Así hay una sola fuente de verdad para las reglas.
//
// Ejemplo desde Python:
//   import ajedrez
//   partida = ajedrez.Partida()
//   partida.jugar("e2", "e4")
//   destinos = ajedrez.clasificar_destinos(partida.posicion, "g8")
//   resultado = ajedrez.buscar(partida, ajedrez.Nivel.AVANZADO)   # en un hilo aparte
//   print(resultado.mejor_san, resultado.explicacion())
//
// En Python las casillas se escriben como texto ("e4"); aquí se convierten al índice 0..63.
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include <string>

#include "ajedrez/asistente.hpp"
#include "ajedrez/busqueda.hpp"
#include "ajedrez/evaluacion.hpp"
#include "ajedrez/generador.hpp"
#include "ajedrez/notacion.hpp"
#include "ajedrez/partida.hpp"
#include "ajedrez/posicion.hpp"
#include "ajedrez/repeticion.hpp"

namespace py = pybind11;
using namespace ajedrez;

namespace {

// Convierte "e4" -> 28; lanza ValueError en Python si el texto no es una casilla.
Casilla casillaDesdeTexto(const std::string& texto) {
    const Casilla c = leerCasilla(texto);
    if (c == SIN_CASILLA) throw py::value_error("Casilla inválida: '" + texto + "' (use 'a1'..'h8').");
    return c;
}

py::object casillaOpcional(Casilla c) {
    if (c == SIN_CASILLA) return py::none();
    return py::str(nombreCasilla(c));
}

}  // namespace

PYBIND11_MODULE(ajedrez, m) {
    m.doc() = "Motor de ajedrez del proyecto MT-7003 (reglas en C++ expuestas a Python).";

    // --- Tipos básicos ---
    py::enum_<Color>(m, "Color")
        .value("BLANCO", Color::Blanco)
        .value("NEGRO", Color::Negro);

    py::enum_<TipoPieza>(m, "TipoPieza")
        .value("NINGUNA", TipoPieza::Ninguna)
        .value("PEON", TipoPieza::Peon)
        .value("CABALLO", TipoPieza::Caballo)
        .value("ALFIL", TipoPieza::Alfil)
        .value("TORRE", TipoPieza::Torre)
        .value("DAMA", TipoPieza::Dama)
        .value("REY", TipoPieza::Rey);

    py::class_<Pieza>(m, "Pieza")
        .def_readonly("tipo", &Pieza::tipo)
        .def_readonly("color", &Pieza::color)
        .def("vacia", &Pieza::vacia)
        .def("letra", [](const Pieza& p) { return std::string(1, letraFen(p)); },
             "Letra FEN: mayúscula = blancas, minúscula = negras, '.' = vacía.")
        .def("__repr__", [](const Pieza& p) { return "<Pieza " + std::string(1, letraFen(p)) + ">"; });

    py::class_<Movimiento>(m, "Movimiento")
        .def_property_readonly("desde", [](const Movimiento& mv) { return nombreCasilla(mv.desde); })
        .def_property_readonly("hasta", [](const Movimiento& mv) { return nombreCasilla(mv.hasta); })
        .def_readonly("promocion", &Movimiento::promocion)
        .def_readonly("captura", &Movimiento::captura)
        .def_readonly("al_paso", &Movimiento::alPaso)
        .def_readonly("enroque", &Movimiento::enroque)
        .def_readonly("doble_paso", &Movimiento::doblePaso)
        .def("texto", &Movimiento::aTexto, "Notación de coordenadas: 'e2e4', 'e7e8q'.")
        .def("__eq__", [](const Movimiento& a, const Movimiento& b) { return a == b; })
        .def("__repr__", [](const Movimiento& mv) { return "<Movimiento " + mv.aTexto() + ">"; });

    // --- Posición ---
    py::class_<Posicion>(m, "Posicion")
        .def_static("inicial", &Posicion::inicial)
        .def_static(
            "desde_fen",
            [](const std::string& fen) {
                LecturaFen r = Posicion::desdeFen(fen);
                if (!r.ok()) throw py::value_error(r.error);  // el mensaje explica qué está mal
                return *r.posicion;
            },
            py::arg("fen"), "Lee un FEN validado; lanza ValueError con el motivo si no es jugable.")
        .def("fen", &Posicion::aFen)
        .def("en", [](const Posicion& p, const std::string& c) { return p.en(casillaDesdeTexto(c)); },
             py::arg("casilla"))
        .def_property_readonly("turno", &Posicion::turno)
        .def_property_readonly("al_paso", [](const Posicion& p) { return casillaOpcional(p.alPaso()); })
        .def("puede_enrocar", [](const Posicion& p, const std::string& letra) {
            // Letra como en FEN: 'K', 'Q', 'k' o 'q'.
            if (letra == "K") return p.puedeEnrocar(ENROQUE_BLANCO_CORTO);
            if (letra == "Q") return p.puedeEnrocar(ENROQUE_BLANCO_LARGO);
            if (letra == "k") return p.puedeEnrocar(ENROQUE_NEGRO_CORTO);
            if (letra == "q") return p.puedeEnrocar(ENROQUE_NEGRO_LARGO);
            throw py::value_error("Use 'K', 'Q', 'k' o 'q'.");
        })
        .def("en_jaque", [](const Posicion& p) { return p.enJaque(); }, "¿Está en jaque el bando en turno?")
        .def("rey", [](const Posicion& p, Color c) { return casillaOpcional(p.rey(c)); }, py::arg("color"),
             "Casilla del rey de ese color (para pintar 'Rey en jaque').")
        .def("jugadas_legales", [](const Posicion& p) { return generarLegales(p); })
        .def("aplicar", &Posicion::aplicar, py::arg("movimiento"),
             "Posición nueva después de una jugada LEGAL (obtenida de jugadas_legales o leer_jugada).")
        .def("__repr__", [](const Posicion& p) { return "<Posicion " + p.aFen() + ">"; });

    m.def("clave_repeticion", &claveRepeticion, py::arg("posicion"),
          "Número que identifica la posición para la triple repetición (piezas, turno, enroques y "
          "al paso legal). Dos posiciones 'iguales' según el enunciado dan la misma clave.");

    m.def("perft", &perft, py::arg("posicion"), py::arg("profundidad"),
          py::call_guard<py::gil_scoped_release>(),  // libera el GIL: no bloquea otros hilos de Python
          "Cuenta las secuencias legales hasta la profundidad dada (verificación del generador).");

    // --- Partida ---
    py::enum_<EstadoPartida>(m, "EstadoPartida")
        .value("EN_CURSO", EstadoPartida::EnCurso)
        .value("JAQUE_MATE", EstadoPartida::JaqueMate)
        .value("AHOGADO", EstadoPartida::Ahogado)
        .value("TRIPLE_REPETICION", EstadoPartida::TripleRepeticion);

    m.def("descripcion_estado", [](EstadoPartida e) { return std::string(descripcionEstado(e)); });

    py::class_<Partida>(m, "Partida")
        .def(py::init<>())
        .def(py::init<const Posicion&>(), py::arg("inicial"))
        // Se devuelve una COPIA de la posición: Python no puede modificar la partida por accidente.
        .def_property_readonly("posicion", [](const Partida& p) { return p.posicion(); })
        .def_property_readonly("estado", &Partida::estado)
        .def_property_readonly("ganador", &Partida::ganador, "Color ganador si hubo mate; None en otro caso.")
        .def("terminada", &Partida::terminada)
        .def("jugadas_legales", &Partida::movimientosLegales)
        .def(
            "jugar",
            [](Partida& p, const std::string& texto) { return p.jugarTexto(texto); },
            py::arg("texto"), "Juega 'e2e4' o 'e7e8q'. Devuelve el Movimiento o None si es ilegal.")
        .def(
            "jugar",
            [](Partida& p, const std::string& desde, const std::string& hasta, TipoPieza promocion) {
                return p.jugar(casillaDesdeTexto(desde), casillaDesdeTexto(hasta), promocion);
            },
            py::arg("desde"), py::arg("hasta"), py::arg("promocion") = TipoPieza::Ninguna,
            "Juega desde -> hasta. En una promoción hay que indicar la pieza; si no, devuelve None.")
        .def("saltar_turno", &Partida::saltarTurno,
             "Botón 'Saltar turno' del Modo Asistente. Devuelve False si el bando en turno está en jaque.")
        .def("repeticiones_actual", &Partida::repeticionesActual)
        .def_property_readonly("jugadas", [](const Partida& p) { return p.jugadas(); })
        .def_property_readonly("jugadas_san", [](const Partida& p) { return p.jugadasSan(); },
                               "Jugadas en notación algebraica ('e4', 'Cf3', 'O-O') para la pestaña Jugadas.");

    // --- Notación ---
    m.def("a_san", &aSan, py::arg("posicion"), py::arg("movimiento"),
          "Notación algebraica en español de una jugada legal: 'Cf3', 'exd5', 'O-O', 'e8=D', 'Dh4#'.");
    m.def("leer_jugada", [](const Posicion& p, const std::string& texto) { return leerJugada(p, texto); },
          py::arg("posicion"), py::arg("texto"),
          "Lee 'Cf3', 'O-O', 'e8=D' o 'g1f3'. Devuelve el Movimiento o None si es ilegal o ambigua.");

    // --- Modo Asistente ---
    py::enum_<TipoDestino>(m, "TipoDestino")
        .value("INVALIDO", TipoDestino::Invalido)      // rojo
        .value("MOVIMIENTO", TipoDestino::Movimiento)  // verde
        .value("CAPTURA", TipoDestino::Captura);       // amarillo

    py::enum_<JugadaEspecial>(m, "JugadaEspecial")
        .value("NINGUNA", JugadaEspecial::Ninguna)
        .value("ENROQUE_CORTO", JugadaEspecial::EnroqueCorto)
        .value("ENROQUE_LARGO", JugadaEspecial::EnroqueLargo)
        .value("AL_PASO", JugadaEspecial::AlPaso)
        .value("PROMOCION", JugadaEspecial::Promocion);

    py::class_<ClasificacionDestino>(m, "ClasificacionDestino")
        .def_readonly("tipo", &ClasificacionDestino::tipo)
        .def_readonly("especial", &ClasificacionDestino::especial)
        .def_readonly("motivo", &ClasificacionDestino::motivo);

    m.def(
        "clasificar_destino",
        [](const Posicion& p, const std::string& desde, const std::string& hasta) {
            return clasificarDestino(p, casillaDesdeTexto(desde), casillaDesdeTexto(hasta));
        },
        py::arg("posicion"), py::arg("desde"), py::arg("hasta"));

    m.def(
        "destinos_para_marcar",
        [](const Posicion& p, const std::string& desde) {
            // {"e4": ClasificacionDestino, ...} solo con las casillas que conviene pintar:
            // legales (verde/amarillo) e inválidas dentro del patrón de la pieza (rojo).
            py::dict r;
            for (const DestinoMarcado& d : destinosParaMarcar(p, casillaDesdeTexto(desde))) {
                r[py::str(nombreCasilla(d.casilla))] = d.clasificacion;
            }
            return r;
        },
        py::arg("posicion"), py::arg("desde"),
        "Destinos a pintar al elegir la pieza en 'desde'. Vacío si no es una pieza del bando en turno.");

    m.def(
        "clasificar_destinos",
        [](const Posicion& p, const std::string& desde) {
            // Diccionario {"a1": ClasificacionDestino, ..., "h8": ...}: cómodo para pintar el tablero.
            py::dict r;
            const auto destinos = clasificarDestinos(p, casillaDesdeTexto(desde));
            for (Casilla c = 0; c < 64; ++c) r[py::str(nombreCasilla(c))] = destinos[static_cast<std::size_t>(c)];
            return r;
        },
        py::arg("posicion"), py::arg("desde"),
        "Clasifica las 64 casillas como destino de la pieza en 'desde' (rojo/verde/amarillo).");

    // --- Evaluación ---
    py::enum_<Nivel>(m, "Nivel")
        .value("BASICO", Nivel::Basico)
        .value("MEDIO", Nivel::Medio)
        .value("AVANZADO", Nivel::Avanzado);
    m.def("nombre_nivel", [](Nivel n) { return std::string(nombreNivel(n)); });

    py::class_<DesgloseEvaluacion>(m, "DesgloseEvaluacion")
        .def_readonly("material", &DesgloseEvaluacion::material)
        .def_readonly("amenazas", &DesgloseEvaluacion::amenazas)
        .def_readonly("seguridad_rey", &DesgloseEvaluacion::seguridadRey)
        .def_readonly("movilidad", &DesgloseEvaluacion::movilidad)
        .def_readonly("control", &DesgloseEvaluacion::control)
        .def_readonly("desarrollo", &DesgloseEvaluacion::desarrollo)
        .def("total", &DesgloseEvaluacion::total)
        .def("texto", &DesgloseEvaluacion::aTexto)
        .def("__repr__", [](const DesgloseEvaluacion& d) { return "<Desglose " + d.aTexto() + ">"; });

    m.def("evaluar", [](const Posicion& p, Nivel n) { return evaluar(p, criteriosDeNivel(n)); },
          py::arg("posicion"), py::arg("nivel"),
          "Evaluación estática con los criterios del nivel, en centipeones, para el bando en turno.");
    m.def("material_blancas_menos_negras", &materialBlancasMenosNegras, py::arg("posicion"),
          "Material de las blancas menos el de las negras, en centipeones (300 = +3 peones).");

    // --- Búsqueda ---
    py::class_<Detener>(m, "Detener",
                        "Bandera para cancelar una búsqueda desde otro hilo (botones Pausar y Detener).")
        .def(py::init<>())
        .def("activar", &Detener::activar)
        .def("reiniciar", &Detener::reiniciar)
        .def_property_readonly("activo", &Detener::activo);

    py::class_<VarianteAnalizada>(m, "VarianteAnalizada")
        .def_readonly("jugada", &VarianteAnalizada::jugada)
        .def_readonly("san", &VarianteAnalizada::san)
        .def_readonly("valor", &VarianteAnalizada::valor)
        .def_readonly("linea", &VarianteAnalizada::linea)
        .def_readonly("linea_san", &VarianteAnalizada::lineaSan)
        .def_readonly("hoja", &VarianteAnalizada::hoja)
        .def_readonly("balance_inmediato", &VarianteAnalizada::balanceInmediato)
        .def_readonly("material_minimo", &VarianteAnalizada::materialMinimo)
        .def_readonly("material_final", &VarianteAnalizada::materialFinal)
        .def_readonly("entrega", &VarianteAnalizada::entrega)
        .def_readonly("combinacion", &VarianteAnalizada::combinacion)
        .def_readonly("final", &VarianteAnalizada::final)
        .def("__repr__", [](const VarianteAnalizada& v) {
            return "<Variante " + v.san + " " + std::to_string(v.valor) + ">";
        });

    py::class_<ResultadoBusqueda>(m, "ResultadoBusqueda")
        .def_readonly("hay_jugada", &ResultadoBusqueda::hayJugada)
        .def_readonly("mejor", &ResultadoBusqueda::mejor)
        .def_readonly("mejor_san", &ResultadoBusqueda::mejorSan)
        .def_readonly("valor", &ResultadoBusqueda::valor)
        .def_readonly("nivel", &ResultadoBusqueda::nivel)
        .def_readonly("bando", &ResultadoBusqueda::bando)
        .def_readonly("profundidad", &ResultadoBusqueda::profundidadAlcanzada)
        .def_readonly("nodos", &ResultadoBusqueda::nodos)
        .def_readonly("segundos", &ResultadoBusqueda::segundos)
        .def_readonly("cancelada", &ResultadoBusqueda::cancelada)
        .def_readonly("alternativas", &ResultadoBusqueda::alternativas)
        .def_readonly("defensas", &ResultadoBusqueda::defensas,
                      "Respuestas del rival a la jugada elegida con la réplica propia (desde el nivel Medio).")
        .def("explicacion", &ResultadoBusqueda::explicacion, py::arg("max_alternativas") = 0,
             "Texto en español para la pestaña Análisis.")
        .def("por_que", &ResultadoBusqueda::porQue, "Por qué se eligió la jugada, en pocas frases.");

    m.def("texto_valor", &textoValor, py::arg("valor"), "'+720 cp', 'mate en 2' o 'recibe mate en 1'.");

    m.def("jugadas_hasta_mate", &jugadasHastaMate, py::arg("valor"),
          "Jugadas hasta el mate (positivo: damos mate; negativo: lo recibimos; 0: no es mate).");

    m.def(
        "buscar",
        [](const Partida& partida, Nivel nivel, Detener* detener, int profundidadMaxima, int tiempoMaximoMs) {
            // Se copian la posición y el historial MIENTRAS se tiene el GIL: así, si la interfaz
            // modifica la partida durante el cálculo, el motor no se entera (trabaja con su copia).
            const Posicion pos = partida.posicion();
            const std::vector<ClaveRepeticion> historial = partida.historial();
            ConfiguracionBusqueda cfg = configuracionDeNivel(nivel);
            // Opcional: seguir profundizando por encima del mínimo del nivel mientras haya tiempo.
            if (profundidadMaxima > cfg.profundidad) cfg.profundidadMaxima = profundidadMaxima;
            if (tiempoMaximoMs > 0) cfg.tiempoMaximoMs = tiempoMaximoMs;
            py::gil_scoped_release sinGil;  // el cálculo en C++ corre en paralelo con Python
            return buscar(pos, historial, cfg, detener);
        },
        py::arg("partida"), py::arg("nivel"), py::arg("detener") = nullptr,
        py::arg("profundidad_maxima") = 0, py::arg("tiempo_maximo_ms") = 0,
        "Calcula la jugada del nivel indicado. Llamarla desde un hilo aparte (threading.Thread): "
        "suelta el GIL, así la interfaz sigue respondiendo. Con detener.activar() se cancela.");

    m.def(
        "buscar",
        [](const Posicion& pos, Nivel nivel, const std::vector<Posicion>& historial, Detener* detener,
           int profundidadMaxima, int tiempoMaximoMs) {
            // Versión para quien solo tiene posiciones (por ejemplo, una lista de FEN): el
            // historial son las posiciones de la partida, de la primera a la actual.
            std::vector<ClaveRepeticion> claves;
            claves.reserve(historial.size() + 1);
            for (const Posicion& h : historial) claves.push_back(claveRepeticion(h));
            const ClaveRepeticion actual = claveRepeticion(pos);
            if (claves.empty() || claves.back() != actual) claves.push_back(actual);
            ConfiguracionBusqueda cfg = configuracionDeNivel(nivel);
            if (profundidadMaxima > cfg.profundidad) cfg.profundidadMaxima = profundidadMaxima;
            if (tiempoMaximoMs > 0) cfg.tiempoMaximoMs = tiempoMaximoMs;
            const Posicion copia = pos;
            py::gil_scoped_release sinGil;
            return buscar(copia, claves, cfg, detener);
        },
        py::arg("posicion"), py::arg("nivel"), py::arg("historial") = std::vector<Posicion>{},
        py::arg("detener") = nullptr, py::arg("profundidad_maxima") = 0, py::arg("tiempo_maximo_ms") = 0,
        "Igual que buscar(partida, ...), pero desde una Posicion y la lista de posiciones previas.");
}
