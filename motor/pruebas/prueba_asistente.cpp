// Pruebas del Modo Asistente: colores de destino (rojo/verde/amarillo), jugadas especiales
// y motivos de error.
#include "ajedrez/asistente.hpp"

#include "ayudas.hpp"

using namespace ajedrez;

namespace {
bool contiene(const std::string& texto, const std::string& parte) {
    return texto.find(parte) != std::string::npos;
}
}  // namespace

PRUEBA(asistente_peon_inicial) {
    const Posicion p = Posicion::inicial();
    VERIFICAR(clasificarDestino(p, cas("e2"), cas("e3")).tipo == TipoDestino::Movimiento);
    VERIFICAR(clasificarDestino(p, cas("e2"), cas("e4")).tipo == TipoDestino::Movimiento);
    const auto e5 = clasificarDestino(p, cas("e2"), cas("e5"));
    VERIFICAR(e5.tipo == TipoDestino::Invalido);
    VERIFICAR(!e5.motivo.empty());
    const auto d2 = clasificarDestino(p, cas("e1"), cas("d2"));
    VERIFICAR(d2.tipo == TipoDestino::Invalido);
    VERIFICAR(contiene(d2.motivo, "propia"));
}

PRUEBA(asistente_turno_equivocado) {
    const auto r = clasificarDestino(Posicion::inicial(), cas("e7"), cas("e5"));
    VERIFICAR(r.tipo == TipoDestino::Invalido);
    VERIFICAR(contiene(r.motivo, "turno"));
}

PRUEBA(asistente_captura_es_amarilla) {
    const Posicion p = fen("4k3/8/8/3p4/4P3/8/8/4K3 w - - 0 1");
    VERIFICAR(clasificarDestino(p, cas("e4"), cas("d5")).tipo == TipoDestino::Captura);
    VERIFICAR(clasificarDestino(p, cas("e4"), cas("e5")).tipo == TipoDestino::Movimiento);
}

PRUEBA(asistente_pieza_clavada) {
    const Posicion p = fen("4k3/4r3/8/8/8/8/4B3/4K3 w - - 0 1");
    const auto r = clasificarDestino(p, cas("e2"), cas("d3"));
    VERIFICAR(r.tipo == TipoDestino::Invalido);
    VERIFICAR(contiene(r.motivo, "clavada"));
}

PRUEBA(asistente_rey_no_entra_en_jaque) {
    const Posicion p = fen("4k3/8/8/8/8/8/3r4/4K3 w - - 0 1");  // torre d2 controla la fila 2
    const auto r = clasificarDestino(p, cas("e1"), cas("f2"));
    VERIFICAR(r.tipo == TipoDestino::Invalido);
    VERIFICAR(contiene(r.motivo, "jaque"));
    VERIFICAR(clasificarDestino(p, cas("e1"), cas("d2")).tipo == TipoDestino::Captura);
}

PRUEBA(asistente_jugadas_especiales) {
    const Posicion enroques = fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
    VERIFICAR(clasificarDestino(enroques, cas("e1"), cas("g1")).especial == JugadaEspecial::EnroqueCorto);
    VERIFICAR(clasificarDestino(enroques, cas("e1"), cas("c1")).especial == JugadaEspecial::EnroqueLargo);

    const auto alPaso = clasificarDestino(fen("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 2"), cas("e5"), cas("d6"));
    VERIFICAR(alPaso.tipo == TipoDestino::Captura);
    VERIFICAR(alPaso.especial == JugadaEspecial::AlPaso);

    const auto corona = clasificarDestino(fen("8/4P3/8/8/8/8/k7/4K3 w - - 0 1"), cas("e7"), cas("e8"));
    VERIFICAR(corona.tipo == TipoDestino::Movimiento);
    VERIFICAR(corona.especial == JugadaEspecial::Promocion);
}

PRUEBA(asistente_explica_enroque_prohibido) {
    const Posicion atacada = fen("4kr2/8/8/8/8/8/8/R3K2R w KQ - 0 1");
    const auto r = clasificarDestino(atacada, cas("e1"), cas("g1"));
    VERIFICAR(r.tipo == TipoDestino::Invalido);
    VERIFICAR(contiene(r.motivo, "atacada"));

    const Posicion sinDerecho = fen("4k3/8/8/8/8/8/8/R3K2R w Q - 0 1");
    VERIFICAR(contiene(clasificarDestino(sinDerecho, cas("e1"), cas("g1")).motivo, "derecho"));
}

PRUEBA(asistente_clasifica_todo_el_tablero) {
    const auto destinos = clasificarDestinos(Posicion::inicial(), cas("g1"));  // caballo
    int legales = 0;
    for (const auto& d : destinos) {
        if (d.tipo != TipoDestino::Invalido) ++legales;
    }
    VERIFICAR_IGUAL(legales, 2);  // f3 y h3
}

namespace {
// Busca una casilla en la lista de destinos marcados; nullptr si no está.
const ClasificacionDestino* marcado(const std::vector<DestinoMarcado>& lista, const char* casilla) {
    for (const auto& d : lista) {
        if (d.casilla == cas(casilla)) return &d.clasificacion;
    }
    return nullptr;
}
}  // namespace

PRUEBA(marcar_rey_con_enroques_y_piezas_propias) {
    // Como en la captura de la interfaz: rey e1 con peones en d2 y f2, enroques libres.
    const Posicion p = fen("r3k2r/8/8/8/8/8/3P1P2/R3K2R w KQkq - 0 1");
    const auto lista = destinosParaMarcar(p, cas("e1"));
    VERIFICAR(marcado(lista, "d2") && marcado(lista, "d2")->tipo == TipoDestino::Invalido);  // pieza propia
    VERIFICAR(marcado(lista, "f2") && marcado(lista, "f2")->tipo == TipoDestino::Invalido);
    VERIFICAR(marcado(lista, "e2") && marcado(lista, "e2")->tipo == TipoDestino::Movimiento);
    VERIFICAR(marcado(lista, "g1") && marcado(lista, "g1")->especial == JugadaEspecial::EnroqueCorto);
    VERIFICAR(marcado(lista, "c1") && marcado(lista, "c1")->especial == JugadaEspecial::EnroqueLargo);
    VERIFICAR(marcado(lista, "e5") == nullptr);  // fuera del alcance del rey: no se pinta
}

PRUEBA(marcar_enroque_prohibido_en_rojo_con_motivo) {
    const Posicion p = fen("4kr2/8/8/8/8/8/8/R3K2R w KQ - 0 1");  // la torre f8 controla f1
    const auto lista = destinosParaMarcar(p, cas("e1"));
    const auto* g1 = marcado(lista, "g1");
    VERIFICAR(g1 && g1->tipo == TipoDestino::Invalido);
    VERIFICAR(g1 && contiene(g1->motivo, "atacada"));
    VERIFICAR(marcado(lista, "c1") && marcado(lista, "c1")->tipo == TipoDestino::Movimiento);
}

PRUEBA(marcar_peon_bloqueado_y_capturas) {
    // Peón e2 con una pieza negra en e3 (bloquea) y otra en d3 (se captura).
    const Posicion p = fen("4k3/8/8/8/8/3pn3/4P3/4K3 w - - 0 1");
    const auto lista = destinosParaMarcar(p, cas("e2"));
    VERIFICAR(marcado(lista, "e3") && marcado(lista, "e3")->tipo == TipoDestino::Invalido);
    VERIFICAR(marcado(lista, "d3") && marcado(lista, "d3")->tipo == TipoDestino::Captura);
    VERIFICAR(marcado(lista, "e4") == nullptr);  // con e3 ocupado no se ofrece el doble paso
    VERIFICAR(marcado(lista, "f3") == nullptr);  // diagonal vacía: no se pinta
}

PRUEBA(marcar_pieza_clavada_todo_en_rojo) {
    const Posicion p = fen("4k3/4r3/8/8/8/8/4B3/4K3 w - - 0 1");
    const auto lista = destinosParaMarcar(p, cas("e2"));
    VERIFICAR(!lista.empty());
    for (const auto& d : lista) VERIFICAR(d.clasificacion.tipo == TipoDestino::Invalido);
}

PRUEBA(marcar_solo_piezas_del_bando_en_turno) {
    VERIFICAR(destinosParaMarcar(Posicion::inicial(), cas("e7")).empty());
    VERIFICAR(destinosParaMarcar(Posicion::inicial(), cas("e4")).empty());
}
