// Pruebas de la notación algebraica en español (la que escribe y muestra la interfaz).
#include "ajedrez/notacion.hpp"

#include "ajedrez/generador.hpp"
#include "ayudas.hpp"

using namespace ajedrez;

namespace {
std::string san(const Posicion& p, const std::string& coordenadas) {
    const auto m = Movimiento::desdeTexto(coordenadas);
    const auto legal = m ? buscarLegal(p, m->desde, m->hasta, m->promocion) : std::nullopt;
    if (!legal) {
        prueba::reportarFallo(__FILE__, __LINE__, "jugada ilegal: " + coordenadas);
        return "";
    }
    return aSan(p, *legal);
}
}  // namespace

PRUEBA(san_jugadas_basicas) {
    const Posicion p = Posicion::inicial();
    VERIFICAR_IGUAL(san(p, "g1f3"), std::string("Cf3"));
    VERIFICAR_IGUAL(san(p, "e2e4"), std::string("e4"));
    const Posicion q = fen("4k3/8/8/3p4/4P3/8/8/4K3 w - - 0 1");
    VERIFICAR_IGUAL(san(q, "e4d5"), std::string("exd5"));
}

PRUEBA(san_enroques_y_promocion) {
    const Posicion p = fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
    VERIFICAR_IGUAL(san(p, "e1g1"), std::string("O-O"));
    VERIFICAR_IGUAL(san(p, "e1c1"), std::string("O-O-O"));
    const Posicion q = fen("8/4P3/8/8/8/8/k7/4K3 w - - 0 1");
    VERIFICAR_IGUAL(san(q, "e7e8q"), std::string("e8=D"));
    VERIFICAR_IGUAL(san(q, "e7e8n"), std::string("e8=C"));
}

PRUEBA(san_desambigua_piezas_iguales) {
    const Posicion caballos = fen("4k3/8/8/8/8/8/8/1N1NK3 w - - 0 1");  // ambos llegan a c3
    VERIFICAR_IGUAL(san(caballos, "b1c3"), std::string("Cbc3"));
    VERIFICAR_IGUAL(san(caballos, "d1c3"), std::string("Cdc3"));
    const Posicion torres = fen("4k3/8/8/R7/8/8/8/R3K3 w - - 0 1");  // misma columna
    VERIFICAR_IGUAL(san(torres, "a1a3"), std::string("T1a3"));
    VERIFICAR_IGUAL(san(torres, "a5a3"), std::string("T5a3"));
}

PRUEBA(san_marca_jaque_y_mate) {
    Posicion p = Posicion::inicial();
    p = jugar(jugar(jugar(p, "f2f3"), "e7e5"), "g2g4");
    VERIFICAR_IGUAL(san(p, "d8h4"), std::string("Dh4#"));
    const Posicion jaque = fen("4k3/8/8/8/8/8/8/R3K3 w - - 0 1");
    VERIFICAR_IGUAL(san(jaque, "a1a8"), std::string("Ta8+"));
}

PRUEBA(leer_jugadas_escritas_por_el_usuario) {
    const Posicion p = Posicion::inicial();
    VERIFICAR(leerJugada(p, "Cf3").has_value());
    VERIFICAR(leerJugada(p, "g1f3").has_value());
    VERIFICAR(leerJugada(p, " e4 ").has_value());
    VERIFICAR(!leerJugada(p, "Cf4").has_value());  // ilegal
    VERIFICAR(!leerJugada(p, "").has_value());

    const Posicion enroques = fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
    VERIFICAR(leerJugada(enroques, "O-O")->enroque);
    VERIFICAR(leerJugada(enroques, "0-0-0")->enroque);

    const Posicion corona = fen("8/4P3/8/8/8/8/k7/4K3 w - - 0 1");
    VERIFICAR(leerJugada(corona, "e8=D")->promocion == TipoPieza::Dama);
    VERIFICAR(leerJugada(corona, "e8C")->promocion == TipoPieza::Caballo);
    VERIFICAR(!leerJugada(corona, "e8").has_value());  // falta la pieza

    const Posicion caballos = fen("4k3/8/8/8/8/8/8/1N1NK3 w - - 0 1");
    VERIFICAR(!leerJugada(caballos, "Cc3").has_value());  // ambigua
    VERIFICAR(leerJugada(caballos, "Cbc3").has_value());

    const Posicion alPaso = fen("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 2");
    VERIFICAR(leerJugada(alPaso, "exd6 a.p.")->alPaso);
    VERIFICAR(leerJugada(alPaso, "ed6").has_value());  // sin la "x" también se acepta
}
