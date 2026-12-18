// Pruebas del estado de la posición: lectura/escritura FEN, ataques y aplicar movimientos.
#include "ajedrez/posicion.hpp"

#include "ayudas.hpp"

using namespace ajedrez;

PRUEBA(posicion_inicial_coincide_con_fen) {
    const Posicion p = Posicion::inicial();
    VERIFICAR_IGUAL(p.aFen(), std::string(FEN_INICIAL));
    VERIFICAR(p.turno() == Color::Blanco);
    VERIFICAR_IGUAL(static_cast<int>(p.enroques()), static_cast<int>(ENROQUE_TODOS));
    VERIFICAR_IGUAL(p.alPaso(), SIN_CASILLA);
    VERIFICAR(p.en(cas("e1")).es(Color::Blanco, TipoPieza::Rey));
    VERIFICAR(p.en(cas("d8")).es(Color::Negro, TipoPieza::Dama));
    VERIFICAR(p.en(cas("e4")).vacia());
}

PRUEBA(fen_ida_y_vuelta) {
    const char* fens[] = {
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
        "rnbqkbnr/ppp1pppp/8/8/3pP3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 3",
        "4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 2",
    };
    for (const char* f : fens) VERIFICAR_IGUAL(fen(f).aFen(), std::string(f));
}

PRUEBA(fen_de_cuatro_campos_usa_contadores_por_defecto) {
    VERIFICAR_IGUAL(fen("4k3/8/8/8/8/8/8/4K3 b - -").aFen(), std::string("4k3/8/8/8/8/8/8/4K3 b - - 0 1"));
}

PRUEBA(fen_invalidos_se_rechazan_con_motivo) {
    const char* invalidos[] = {
        "",                                                            // vacío
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP w KQkq - 0 1",             // 7 filas
        "rnbqkbnr/pppppppp/9/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",    // fila de 9
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR x KQkq - 0 1",    // turno raro
        "4k3/8/8/8/8/8/8/8 w - - 0 1",                                 // falta rey blanco
        "4k3/8/8/8/8/8/8/3KK3 w - - 0 1",                              // dos reyes blancos
        "4k2P/8/8/8/8/8/8/4K3 w - - 0 1",                              // peón en la fila 8
        "4k3/8/8/8/8/8/8/4K3 w K - 0 1",                               // enroque sin torre
        "4k3/8/8/8/8/8/8/R3K2R w KQX - 0 1",                           // letra de enroque rara
        "4k3/8/8/3pP3/8/8/8/4K3 w - e6 0 2",                           // al paso sin doble paso
        "4k3/8/8/8/8/8/8/4R1K1 w - - 0 1",                             // negras en jaque sin turno
    };
    for (const char* f : invalidos) {
        const LecturaFen r = Posicion::desdeFen(f);
        VERIFICAR(!r.ok());
        VERIFICAR(!r.error.empty());
    }
}

PRUEBA(casillas_atacadas_en_la_inicial) {
    const Posicion p = Posicion::inicial();
    VERIFICAR(p.atacada(cas("e3"), Color::Blanco));   // peones d2 y f2
    VERIFICAR(p.atacada(cas("f3"), Color::Blanco));   // caballo g1, peones e2 y g2
    VERIFICAR(!p.atacada(cas("e4"), Color::Blanco));  // nadie llega todavía
    VERIFICAR(p.atacada(cas("f6"), Color::Negro));
    VERIFICAR(!p.enJaque());
}

PRUEBA(rayos_se_bloquean_con_la_primera_pieza) {
    // Torre blanca en a1, peón propio en a4: ataca a2 y a3 pero no a5.
    const Posicion p = fen("4k3/8/8/8/P7/8/8/R3K3 w - - 0 1");
    VERIFICAR(p.atacada(cas("a3"), Color::Blanco));
    VERIFICAR(!p.atacada(cas("a5"), Color::Blanco));
}

PRUEBA(aplicar_doble_paso_marca_al_paso) {
    const Posicion p = jugar(Posicion::inicial(), "e2e4");
    VERIFICAR_IGUAL(p.aFen(), std::string("rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1"));
}

PRUEBA(aplicar_enroque_mueve_la_torre_y_quita_derechos) {
    const Posicion inicio = fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
    VERIFICAR_IGUAL(jugar(inicio, "e1g1").aFen(), std::string("r3k2r/8/8/8/8/8/8/R4RK1 b kq - 1 1"));
    VERIFICAR_IGUAL(jugar(inicio, "e1c1").aFen(), std::string("r3k2r/8/8/8/8/8/8/2KR3R b kq - 1 1"));
    const Posicion negro = fen("r3k2r/8/8/8/8/8/8/R3K2R b KQkq - 0 1");
    VERIFICAR_IGUAL(jugar(negro, "e8g8").aFen(), std::string("r4rk1/8/8/8/8/8/8/R3K2R w KQ - 1 2"));
    VERIFICAR_IGUAL(jugar(negro, "e8c8").aFen(), std::string("2kr3r/8/8/8/8/8/8/R3K2R w KQ - 1 2"));
}

PRUEBA(capturar_una_torre_quita_el_enroque_del_rival) {
    // Txa8: las blancas pierden el largo (su torre salió de a1) y las negras el largo (perdieron a8).
    const Posicion p = jugar(fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1"), "a1a8");
    VERIFICAR_IGUAL(p.aFen(), std::string("R3k2r/8/8/8/8/8/8/4K2R b Kk - 0 1"));
}

PRUEBA(captura_al_paso_retira_el_peon_correcto) {
    const Posicion p = jugar(fen("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 2"), "e5d6");
    VERIFICAR_IGUAL(p.aFen(), std::string("4k3/8/3P4/8/8/8/8/4K3 b - - 0 2"));
}

PRUEBA(promocion_coloca_la_pieza_elegida) {
    const Posicion p = fen("8/4P3/8/8/8/8/k7/4K3 w - - 0 1");
    VERIFICAR_IGUAL(jugar(p, "e7e8n").aFen(), std::string("4N3/8/8/8/8/8/k7/4K3 b - - 0 1"));
    VERIFICAR_IGUAL(jugar(p, "e7e8q").aFen(), std::string("4Q3/8/8/8/8/8/k7/4K3 b - - 0 1"));
}
