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
//   print(partida.posicion.fen())
//
// En Python las casillas se escriben como texto ("e4"); aquí se convierten al índice 0..63.
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include <string>

#include "ajedrez/asistente.hpp"
#include "ajedrez/generador.hpp"
#include "ajedrez/partida.hpp"
#include "ajedrez/posicion.hpp"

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
        .def("jugadas_legales", [](const Posicion& p) { return generarLegales(p); })
        .def("__repr__", [](const Posicion& p) { return "<Posicion " + p.aFen() + ">"; });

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
        .def_property_readonly("jugadas", [](const Partida& p) { return p.jugadas(); });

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
}
