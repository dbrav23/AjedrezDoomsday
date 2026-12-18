// Pruebas de la partida: fin por mate, ahogado y triple repetición; historial; saltar turno.
#include "ajedrez/partida.hpp"

#include "ayudas.hpp"

using namespace ajedrez;

namespace {
void jugarSecuencia(Partida& partida, std::initializer_list<const char*> jugadas) {
    for (const char* j : jugadas) {
        if (!partida.jugarTexto(j)) prueba::reportarFallo(__FILE__, __LINE__, std::string("no se pudo jugar ") + j);
    }
}
}  // namespace

PRUEBA(mate_del_loco) {
    Partida partida;
    jugarSecuencia(partida, {"f2f3", "e7e5", "g2g4", "d8h4"});
    VERIFICAR(partida.estado() == EstadoPartida::JaqueMate);
    VERIFICAR(partida.ganador() == Color::Negro);
    VERIFICAR(partida.movimientosLegales().empty());
    VERIFICAR(!partida.jugarTexto("a2a3"));  // la partida terminó
}

PRUEBA(mate_del_pasillo) {
    Partida partida(fen("6k1/5ppp/8/8/8/8/8/R5K1 w - - 0 1"));
    jugarSecuencia(partida, {"a1a8"});
    VERIFICAR(partida.estado() == EstadoPartida::JaqueMate);
    VERIFICAR(partida.ganador() == Color::Blanco);
}

PRUEBA(ahogado_es_tablas) {
    // Dama a f7: el rey negro en h8 no está en jaque pero no tiene casillas.
    Partida partida(fen("7k/8/6K1/8/8/8/5Q2/8 w - - 0 1"));
    jugarSecuencia(partida, {"f2f7"});
    VERIFICAR(partida.estado() == EstadoPartida::Ahogado);
    VERIFICAR(!partida.ganador().has_value());
}

PRUEBA(triple_repeticion_cuenta_la_posicion_inicial) {
    Partida partida;
    // Los caballos salen y vuelven: la posición inicial reaparece cada 4 semijugadas.
    jugarSecuencia(partida, {"g1f3", "g8f6", "f3g1", "f6g8"});
    VERIFICAR_IGUAL(partida.repeticionesActual(), 2);
    VERIFICAR(partida.estado() == EstadoPartida::EnCurso);
    jugarSecuencia(partida, {"g1f3", "g8f6", "f3g1"});
    VERIFICAR(partida.estado() == EstadoPartida::EnCurso);
    jugarSecuencia(partida, {"f6g8"});  // tercera aparición (inicial + 2)
    VERIFICAR_IGUAL(partida.repeticionesActual(), 3);
    VERIFICAR(partida.estado() == EstadoPartida::TripleRepeticion);
}

PRUEBA(repeticion_ignora_al_paso_imposible) {
    // Tras 1.e4 el FEN marca e3, pero ningún peón negro puede capturar: es la misma posición.
    const Posicion conMarca = jugar(Posicion::inicial(), "e2e4");
    const Posicion sinMarca = fen("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1");
    VERIFICAR_IGUAL(claveRepeticion(conMarca), claveRepeticion(sinMarca));
}

PRUEBA(repeticion_distingue_al_paso_legal) {
    const Posicion conAlPaso = fen("4k3/8/8/8/3pP3/8/8/4K3 b - e3 0 1");
    const Posicion sinAlPaso = fen("4k3/8/8/8/3pP3/8/8/4K3 b - - 0 1");
    VERIFICAR(claveRepeticion(conAlPaso) != claveRepeticion(sinAlPaso));
}

PRUEBA(repeticion_ignora_al_paso_que_dejaria_al_rey_en_jaque) {
    // dxe3 al paso retiraría d4 y e4 de la fila 4 y la torre h4 daría jaque al rey a4:
    // la captura es pseudo-legal pero ilegal, así que no cuenta para la repetición.
    const Posicion conMarca = fen("8/8/8/8/k2pP2R/8/8/4K3 b - e3 0 1");
    const Posicion sinMarca = fen("8/8/8/8/k2pP2R/8/8/4K3 b - - 0 1");
    VERIFICAR(!hayAlPasoLegal(conMarca));
    VERIFICAR_IGUAL(claveRepeticion(conMarca), claveRepeticion(sinMarca));
}

PRUEBA(repeticion_distingue_turno_y_enroques) {
    const Posicion a = fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
    const Posicion b = fen("r3k2r/8/8/8/8/8/8/R3K2R w Kkq - 0 1");
    const Posicion c = fen("r3k2r/8/8/8/8/8/8/R3K2R b KQkq - 0 1");
    VERIFICAR(claveRepeticion(a) != claveRepeticion(b));
    VERIFICAR(claveRepeticion(a) != claveRepeticion(c));
}

PRUEBA(jugada_ilegal_no_cambia_la_partida) {
    Partida partida;
    VERIFICAR(!partida.jugarTexto("e2e5"));
    VERIFICAR(!partida.jugarTexto("e7e5"));  // no es el turno de las negras
    VERIFICAR(!partida.jugarTexto("xyz"));
    VERIFICAR_IGUAL(partida.jugadas().size(), std::size_t{0});
    VERIFICAR_IGUAL(partida.historial().size(), std::size_t{1});
    VERIFICAR(partida.posicion().mismoEstado(Posicion::inicial()));
}

PRUEBA(promocion_exige_elegir_pieza) {
    Partida partida(fen("8/4P3/8/8/8/8/k7/4K3 w - - 0 1"));
    VERIFICAR(!partida.jugar(cas("e7"), cas("e8")));  // falta la pieza: la interfaz debe preguntar
    const auto m = partida.jugar(cas("e7"), cas("e8"), TipoPieza::Torre);
    VERIFICAR(m.has_value());
    VERIFICAR(partida.posicion().en(cas("e8")).es(Color::Blanco, TipoPieza::Torre));
}

PRUEBA(saltar_turno_reinicia_historial_y_anula_al_paso) {
    Partida partida;
    jugarSecuencia(partida, {"e2e4"});
    VERIFICAR_IGUAL(partida.posicion().alPaso(), cas("e3"));
    VERIFICAR(partida.saltarTurno());
    VERIFICAR(partida.posicion().turno() == Color::Blanco);
    VERIFICAR_IGUAL(partida.posicion().alPaso(), SIN_CASILLA);
    VERIFICAR_IGUAL(partida.historial().size(), std::size_t{1});
    VERIFICAR(partida.jugadas().empty());
}

PRUEBA(saltar_turno_se_rechaza_en_jaque) {
    Partida partida(fen("k7/8/8/8/8/8/4r3/4K3 w - - 0 1"));
    VERIFICAR(!partida.saltarTurno());
    VERIFICAR(partida.posicion().turno() == Color::Blanco);
}
