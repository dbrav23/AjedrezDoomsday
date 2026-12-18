// Pruebas del generador de movimientos.
//
// La parte central es perft: contar todas las secuencias legales hasta cierta profundidad
// en posiciones de referencia y comparar con los valores publicados en
// https://www.chessprogramming.org/Perft_Results. Estas posiciones están elegidas para
// ejercitar enroques, al paso, promociones, clavadas y jaques descubiertos; un solo error
// de reglas cambia los totales.
#include "ajedrez/generador.hpp"

#include <cstdint>

#include "ayudas.hpp"

using namespace ajedrez;

namespace {
void verificarPerft(const std::string& f, std::initializer_list<std::uint64_t> esperados) {
    const Posicion p = fen(f);
    int profundidad = 1;
    for (std::uint64_t esperado : esperados) {
        VERIFICAR_IGUAL(perft(p, profundidad), esperado);
        ++profundidad;
    }
}
}  // namespace

PRUEBA(perft_posicion_inicial) {
    verificarPerft(std::string(FEN_INICIAL), {20, 400, 8902, 197281});
}

PRUEBA(perft_kiwipete) {  // enroques, clavadas, al paso, muchas capturas
    verificarPerft("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", {48, 2039, 97862});
}

PRUEBA(perft_posicion_3_al_paso_y_clavadas_horizontales) {
    verificarPerft("8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", {14, 191, 2812, 43238});
}

PRUEBA(perft_posicion_4_promociones) {
    verificarPerft("r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", {6, 264, 9467});
}

PRUEBA(perft_posicion_5) {
    verificarPerft("rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", {44, 1486, 62379});
}

PRUEBA(perft_posicion_6) {
    verificarPerft("r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10", {46, 2079, 89890});
}

PRUEBA(en_jaque_solo_hay_respuestas_al_jaque) {
    // La torre negra en e2 (sin defensa) da jaque al rey e1. Las únicas respuestas son
    // del rey: capturarla (Rxe2) o ir a d1/f1; d2 y f2 siguen atacadas por la torre.
    const Posicion p = fen("k7/8/8/8/8/8/4r3/4K3 w - - 0 1");
    VERIFICAR(p.enJaque());
    for (const Movimiento& m : generarLegales(p)) VERIFICAR_IGUAL(m.desde, cas("e1"));
    VERIFICAR(buscarLegal(p, cas("e1"), cas("e2")).has_value());   // Rxe2
    VERIFICAR(!buscarLegal(p, cas("e1"), cas("f2")).has_value());  // sigue en la fila 2
}

PRUEBA(pieza_clavada_no_puede_salir_de_la_linea) {
    const Posicion p = fen("4k3/4r3/8/8/8/8/4B3/4K3 w - - 0 1");  // alfil e2 clavado por la torre e7
    for (const Movimiento& m : generarLegales(p)) VERIFICAR(m.desde != cas("e2"));
}

PRUEBA(promocion_genera_las_cuatro_piezas) {
    const Posicion p = fen("8/4P3/8/8/8/8/k7/4K3 w - - 0 1");
    int promociones = 0;
    for (const Movimiento& m : generarLegales(p)) {
        if (m.desde == cas("e7")) {
            VERIFICAR(m.esPromocion());
            ++promociones;
        }
    }
    VERIFICAR_IGUAL(promociones, 4);
}

PRUEBA(no_se_enroca_a_traves_de_casilla_atacada) {
    // La torre negra en f8 controla f1: el corto queda prohibido, el largo sigue permitido.
    const Posicion p = fen("4kr2/8/8/8/8/8/8/R3K2R w KQ - 0 1");
    VERIFICAR(!buscarLegal(p, cas("e1"), cas("g1")).has_value());
    VERIFICAR(buscarLegal(p, cas("e1"), cas("c1")).has_value());
}

PRUEBA(al_paso_solo_en_el_turno_inmediato) {
    // 1.e4 ... con un peón negro en d4: puede capturar al paso ahora...
    Posicion p = fen("4k3/8/8/8/3p4/8/4P3/4K3 w - - 0 1");
    p = jugar(p, "e2e4");
    VERIFICAR(buscarLegal(p, cas("d4"), cas("e3")).has_value());
    VERIFICAR(hayAlPasoLegal(p));
    // ...pero si las negras juegan otra cosa y las blancas responden, la oportunidad caduca.
    p = jugar(jugar(p, "e8d8"), "e1d1");
    VERIFICAR(!buscarLegal(p, cas("d4"), cas("e3")).has_value());
}
