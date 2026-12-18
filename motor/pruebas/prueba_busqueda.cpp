// Pruebas de la búsqueda por nivel, con las situaciones que pide la rúbrica (sección X):
//   Básico   captura ventajosa de una dama desprotegida, comparada con otra captura.
//   Medio    captura cuyo beneficio se pierde tras la respuesta del rival.
//   Avanzado mate forzado en dos jugadas (3 semijugadas), sus defensas y su combinación.
// Cada situación tiene una versión sencilla y una "de partida"; las mismas posiciones están en
// interfaz_grafica/interfaz/posiciones_prueba.py para cargarlas en la demostración.
// Además: cancelación desde otro hilo, límite de tiempo, mate/ahogado/repetición en las
// variantes y determinismo.
#include "ajedrez/busqueda.hpp"

#include <chrono>
#include <thread>

#include "ajedrez/partida.hpp"
#include "ayudas.hpp"

using namespace ajedrez;

namespace {

ResultadoBusqueda buscarNivel(const Posicion& p, Nivel n) {
    return buscar(p, {}, configuracionDeNivel(n));
}

const VarianteAnalizada* alternativa(const ResultadoBusqueda& r, const std::string& coordenadas) {
    for (const VarianteAnalizada& v : r.alternativas) {
        if (v.jugada.aTexto() == coordenadas) return &v;
    }
    prueba::reportarFallo(__FILE__, __LINE__, "no se analizó la alternativa " + coordenadas);
    return nullptr;
}

}  // namespace

PRUEBA(basico_captura_la_dama_desprotegida) {
    // Material antes: blancas C+T = 820, negras D+P = 1000 -> -180 para las blancas.
    // Cxd5 gana la dama: 820 - 100 = +720. Txa7 solo un peón: 820 - 900 = -80.
    const Posicion p = fen("4k3/p7/8/3q4/8/4N3/8/R3K3 w - - 0 1");
    const ResultadoBusqueda r = buscarNivel(p, Nivel::Basico);
    VERIFICAR(r.hayJugada);
    VERIFICAR_IGUAL(r.mejorSan, std::string("Cxd5"));
    VERIFICAR_IGUAL(r.valor, 720);
    VERIFICAR_IGUAL(r.alternativas.front().balanceInmediato, 900);
    VERIFICAR_IGUAL(r.profundidadAlcanzada, 1);
    if (const auto* torre = alternativa(r, "a1a7")) {
        VERIFICAR_IGUAL(torre->valor, -80);
        VERIFICAR_IGUAL(torre->balanceInmediato, 100);
    }
    // Se analizaron todas las jugadas legales.
    VERIFICAR_IGUAL(r.alternativas.size(), generarLegales(p).size());
}

PRUEBA(medio_rechaza_la_captura_envenenada) {
    // Dxd6 gana un peón... pero c7xd6 recupera la dama.
    const Posicion p = fen("4k3/2p5/3p4/8/8/8/8/3QK3 w - - 0 1");

    const ResultadoBusqueda basico = buscarNivel(p, Nivel::Basico);
    VERIFICAR_IGUAL(basico.mejor.aTexto(), std::string("d1d6"));  // solo ve la ganancia inmediata

    const ResultadoBusqueda medio = buscarNivel(p, Nivel::Medio);
    VERIFICAR(medio.mejor.aTexto() != "d1d6");
    VERIFICAR(medio.valor >= 0);
    if (const auto* captura = alternativa(medio, "d1d6")) {
        // Antes: D contra 2 peones = +700. Tras Dxd6 cxd6: 0 contra 1 peón = -100.
        VERIFICAR(captura->valor < medio.valor - 500);
        VERIFICAR_IGUAL(captura->balanceInmediato, 100);
        VERIFICAR_IGUAL(captura->materialFinal, -800);
        VERIFICAR_IGUAL(captura->lineaSan.size(), std::size_t{2});
        if (captura->lineaSan.size() == 2) VERIFICAR_IGUAL(captura->lineaSan[1], std::string("cxd6"));
    }
}

PRUEBA(avanzado_resuelve_mate_en_dos) {
    // 1.Te8+ Txe8 2.Txe8#: tres semijugadas. El Medio (dos semijugadas) no lo ve.
    const Posicion p = fen("r5k1/5ppp/8/8/8/8/4RPPP/4R1K1 w - - 0 1");
    const ResultadoBusqueda r = buscarNivel(p, Nivel::Avanzado);
    VERIFICAR_IGUAL(r.mejorSan, std::string("Te8+"));
    VERIFICAR_IGUAL(jugadasHastaMate(r.valor), 2);
    VERIFICAR(r.profundidadAlcanzada >= 3);
    const VarianteAnalizada& v = r.alternativas.front();
    VERIFICAR_IGUAL(v.final, std::string("mate"));
    VERIFICAR(v.combinacion);  // entrega la torre (-500) y da mate
    VERIFICAR_IGUAL(v.lineaSan.size(), std::size_t{3});
    if (v.lineaSan.size() == 3) {
        VERIFICAR_IGUAL(v.lineaSan[1], std::string("Txe8"));
        VERIFICAR_IGUAL(v.lineaSan[2], std::string("Txe8#"));
    }

    // Es una combinación: el rival captura la torre que acaba de llegar a e8 (entrega 500 cp).
    VERIFICAR_IGUAL(v.entrega, -500);
    // Defensas: el rival tiene una sola respuesta legal, Txe8, y la réplica Txe8# da mate.
    VERIFICAR_IGUAL(r.defensas.size(), std::size_t{1});
    if (r.defensas.size() == 1) {
        VERIFICAR_IGUAL(r.defensas[0].lineaSan.size(), std::size_t{3});
        VERIFICAR_IGUAL(r.defensas[0].final, std::string("mate"));
        VERIFICAR_IGUAL(r.defensas[0].valor, r.valor);
    }
    VERIFICAR(r.porQue().find("combinación") != std::string::npos);

    const ResultadoBusqueda medio = buscarNivel(p, Nivel::Medio);
    VERIFICAR(!esValorDeMate(medio.valor));
}

// --- Versiones "de partida" de las tres pruebas (más piezas y más alternativas) ------------

PRUEBA(basico_dama_desprotegida_en_la_apertura) {
    // La dama negra en d5 no tiene defensa y el caballo de c3 la ataca. Otra captura posible:
    // el caballo de e5 (dxe5 o Cxe5, +320). El Básico compara el material inmediato.
    const Posicion p = fen("r1b1kb1r/ppp2ppp/8/3qn3/3P4/2N2N2/PPP2PPP/R1BQKB1R w KQkq - 0 7");
    for (Nivel n : {Nivel::Basico, Nivel::Medio, Nivel::Avanzado}) VERIFICAR_IGUAL(buscarNivel(p, n).mejorSan, std::string("Cxd5"));
    const ResultadoBusqueda r = buscarNivel(p, Nivel::Basico);
    VERIFICAR_IGUAL(r.alternativas.front().balanceInmediato, 900);
    if (const auto* peon = alternativa(r, "d4e5")) {
        VERIFICAR_IGUAL(peon->balanceInmediato, 320);
        VERIFICAR_IGUAL(r.valor - peon->valor, 900 - 320);  // la diferencia es solo de material
    }
    VERIFICAR(r.defensas.empty());  // con una semijugada no se mira la respuesta del rival
    const std::string porQue = r.porQue();
    VERIFICAR(porQue.find("gana +900 cp") != std::string::npos);
    VERIFICAR(porQue.find("gana +320 cp") != std::string::npos);
}

PRUEBA(medio_torre_defendida_y_alternativa_preferida) {
    // Dxd8+ gana una torre (+500), pero el alfil de g5 recaptura la dama (Axd8): -400.
    // Cxg5 gana el alfil, pero deja la dama en d2 al alcance de la torre (Txd2).
    // Dxg5 gana el mismo alfil y saca la dama del ataque: es la alternativa preferida.
    const Posicion p = fen("3r2k1/pp3ppp/2n5/6b1/8/2P2N1P/PP1Q1PP1/6K1 w - - 0 1");
    VERIFICAR_IGUAL(buscarNivel(p, Nivel::Basico).mejorSan, std::string("Dxd8+"));

    const ResultadoBusqueda r = buscarNivel(p, Nivel::Medio);
    VERIFICAR_IGUAL(r.mejorSan, std::string("Dxg5"));
    VERIFICAR_IGUAL(r.alternativas.front().materialFinal, 330);
    if (const auto* torre = alternativa(r, "d2d8")) {
        VERIFICAR_IGUAL(torre->balanceInmediato, 500);
        VERIFICAR_IGUAL(torre->materialFinal, -400);
        VERIFICAR_IGUAL(torre->lineaSan.size(), std::size_t{2});
        if (torre->lineaSan.size() == 2) VERIFICAR_IGUAL(torre->lineaSan[1], std::string("Axd8"));
        VERIFICAR(torre->valor < r.valor);
    }
    if (const auto* caballo = alternativa(r, "f3g5")) {
        VERIFICAR_IGUAL(caballo->materialFinal, 330 - 900);
        if (caballo->lineaSan.size() == 2) VERIFICAR_IGUAL(caballo->lineaSan[1], std::string("Txd2"));
    }
    // El Medio considera todas las respuestas del rival a Dxg5; la peor para nosotros es la esperada.
    VERIFICAR_IGUAL(r.defensas.size(), generarLegales(p.aplicar(r.mejor)).size());
    if (!r.defensas.empty()) VERIFICAR_IGUAL(r.defensas.front().valor, r.valor);
    VERIFICAR(r.porQue().find("Se descartó Dxd8+") != std::string::npos);

    VERIFICAR_IGUAL(buscarNivel(p, Nivel::Avanzado).mejorSan, std::string("Dxg5"));
}

PRUEBA(avanzado_mate_en_dos_con_jugada_tranquila) {
    // 1.Te7! no da jaque: amenaza Dxc7#. Las 17 respuestas de las negras pierden: la mayoría
    // con Dxc7#; si las negras cubren c7 (c6, c5, Tc6) o el rey va a b8, Dh8#.
    // El Básico y el Medio no ven el mate y ganan la torre con Axb6.
    const Posicion p = fen("2k5/ppp5/1r6/4R3/8/2Q5/PPP2B2/2K5 w - - 0 1");
    VERIFICAR_IGUAL(buscarNivel(p, Nivel::Basico).mejorSan, std::string("Axb6"));
    VERIFICAR_IGUAL(buscarNivel(p, Nivel::Medio).mejorSan, std::string("Axb6"));

    const ResultadoBusqueda r = buscarNivel(p, Nivel::Avanzado);
    VERIFICAR_IGUAL(r.mejorSan, std::string("Te7"));
    VERIFICAR_IGUAL(jugadasHastaMate(r.valor), 2);
    VERIFICAR(!esValorDeMate(r.alternativas[1].valor));   // la clave es única
    VERIFICAR(!r.alternativas.front().combinacion);      // no entrega material
    VERIFICAR_IGUAL(r.defensas.size(), std::size_t{17});
    for (const VarianteAnalizada& d : r.defensas) {
        VERIFICAR_IGUAL(d.valor, r.valor);              // todas terminan en mate en 2
        VERIFICAR_IGUAL(d.final, std::string("mate"));
        VERIFICAR_IGUAL(d.lineaSan.size(), std::size_t{3});
        if (d.lineaSan.size() == 3 && d.lineaSan[1] == "c6") VERIFICAR_IGUAL(d.lineaSan[2], std::string("Dh8#"));
    }
    VERIFICAR(r.porQue().find("17 respuestas legales y todas terminan en mate") != std::string::npos);
}

PRUEBA(basico_no_analiza_defensas_y_medio_si) {
    const Posicion p = Posicion::inicial();
    VERIFICAR(buscarNivel(p, Nivel::Basico).defensas.empty());
    const ResultadoBusqueda m = buscarNivel(p, Nivel::Medio);
    VERIFICAR_IGUAL(m.defensas.size(), std::size_t{20});
    if (!m.defensas.empty()) {
        VERIFICAR_IGUAL(m.defensas.front().valor, m.valor);
        // En un empate va primero la respuesta de la línea esperada.
        VERIFICAR(m.defensas.front().linea[1] == m.alternativas.front().linea[1]);
    }
}

PRUEBA(mate_en_una_lo_ve_hasta_el_basico) {
    const Posicion p = fen("6k1/5ppp/8/8/8/8/8/R5K1 w - - 0 1");
    const ResultadoBusqueda r = buscarNivel(p, Nivel::Basico);
    VERIFICAR_IGUAL(r.mejorSan, std::string("Ta8#"));
    VERIFICAR_IGUAL(jugadasHastaMate(r.valor), 1);
}

PRUEBA(evita_ahogar_cuando_va_ganando) {
    // Df7 ahogaría al rey negro (tablas); con la dama de más, cualquier otra jugada es mejor.
    const Posicion p = fen("7k/8/6K1/8/8/8/5Q2/8 w - - 0 1");
    const ResultadoBusqueda r = buscarNivel(p, Nivel::Basico);
    VERIFICAR(r.mejor.aTexto() != "f2f7");
    if (const auto* ahogado = alternativa(r, "f2f7")) {
        VERIFICAR_IGUAL(ahogado->valor, 0);
        VERIFICAR_IGUAL(ahogado->final, std::string("ahogado"));
    }
}

PRUEBA(la_variante_termina_en_triple_repeticion) {
    Partida partida;
    for (const char* j : {"g1f3", "g8f6", "f3g1", "f6g8", "g1f3", "g8f6", "f3g1"}) partida.jugarTexto(j);
    // Si las negras vuelven con Cg8, la posición inicial aparece por tercera vez: tablas.
    const ResultadoBusqueda r = buscar(partida, Nivel::Medio);
    if (const auto* repetir = alternativa(r, "f6g8")) {
        VERIFICAR_IGUAL(repetir->valor, 0);
        VERIFICAR_IGUAL(repetir->final, std::string("triple repetición"));
    }
}

PRUEBA(posicion_terminada_no_tiene_jugada) {
    const ResultadoBusqueda r = buscarNivel(fen("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1"), Nivel::Avanzado);
    VERIFICAR(!r.hayJugada);
    VERIFICAR(r.alternativas.empty());
}

PRUEBA(cancelar_antes_de_empezar) {
    Detener detener;
    detener.activar();
    const ResultadoBusqueda r = buscar(Posicion::inicial(), {}, configuracionDeNivel(Nivel::Avanzado), &detener);
    VERIFICAR(r.cancelada);
    VERIFICAR(!r.hayJugada);
}

PRUEBA(cancelar_desde_otro_hilo) {
    // Búsqueda muy profunda sin límite de tiempo: solo termina porque otro hilo la cancela.
    ConfiguracionBusqueda cfg = configuracionDeNivel(Nivel::Avanzado);
    cfg.profundidadMaxima = 30;
    Detener detener;
    ResultadoBusqueda r;
    const auto inicio = std::chrono::steady_clock::now();
    std::thread motor([&] { r = buscar(Posicion::inicial(), {}, cfg, &detener); });
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    detener.activar();  // lo que haría el botón Pausar
    motor.join();
    const double segundos = std::chrono::duration<double>(std::chrono::steady_clock::now() - inicio).count();
    VERIFICAR(r.cancelada);
    VERIFICAR(segundos < 5.0);  // respondió a la cancelación, no terminó la búsqueda
}

PRUEBA(limite_de_tiempo_respeta_la_profundidad_minima) {
    ConfiguracionBusqueda cfg = configuracionDeNivel(Nivel::Avanzado);
    cfg.profundidadMaxima = 30;
    cfg.tiempoMaximoMs = 200;
    const ResultadoBusqueda r = buscar(Posicion::inicial(), {}, cfg);
    VERIFICAR(r.hayJugada);
    VERIFICAR(!r.cancelada);
    VERIFICAR(r.profundidadAlcanzada >= 3);
    VERIFICAR(r.profundidadAlcanzada < 30);
}

PRUEBA(misma_posicion_misma_jugada) {
    const Posicion p = Posicion::inicial();
    for (Nivel n : {Nivel::Basico, Nivel::Medio, Nivel::Avanzado}) {
        VERIFICAR(buscarNivel(p, n).mejor == buscarNivel(p, n).mejor);
    }
}

PRUEBA(niveles_mas_altos_analizan_mas) {
    const Posicion p = fen("r1bqkbnr/pppp1ppp/2n5/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 2 3");
    const ResultadoBusqueda b = buscarNivel(p, Nivel::Basico);
    const ResultadoBusqueda m = buscarNivel(p, Nivel::Medio);
    const ResultadoBusqueda a = buscarNivel(p, Nivel::Avanzado);
    VERIFICAR_IGUAL(b.profundidadAlcanzada, 1);
    VERIFICAR_IGUAL(m.profundidadAlcanzada, 2);
    VERIFICAR_IGUAL(a.profundidadAlcanzada, 3);
    VERIFICAR(b.nodos < m.nodos);
    VERIFICAR(m.nodos < a.nodos);
    VERIFICAR(a.explicacion().find("Elegida:") != std::string::npos);
}
