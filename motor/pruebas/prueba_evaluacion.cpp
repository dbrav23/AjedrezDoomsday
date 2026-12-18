// Pruebas de la evaluación estática y de sus criterios.
#include "ajedrez/evaluacion.hpp"

#include "ayudas.hpp"

using namespace ajedrez;

namespace {
const Criterios TODOS = criteriosDeNivel(Nivel::Avanzado);
}

PRUEBA(posicion_inicial_vale_cero_para_todos_los_criterios) {
    // Es simétrica: ningún criterio puede favorecer a un bando.
    const DesgloseEvaluacion d = evaluar(Posicion::inicial(), TODOS);
    VERIFICAR_IGUAL(d.material, 0);
    VERIFICAR_IGUAL(d.amenazas, 0);
    VERIFICAR_IGUAL(d.seguridadRey, 0);
    VERIFICAR_IGUAL(d.movilidad, 0);
    VERIFICAR_IGUAL(d.control, 0);
}

PRUEBA(material_desde_el_bando_en_turno) {
    VERIFICAR_IGUAL(evaluar(fen("4k3/8/8/8/8/8/8/3QK3 w - - 0 1"), Criterios{}).material, 900);
    VERIFICAR_IGUAL(evaluar(fen("4k3/8/8/8/8/8/8/3QK3 b - - 0 1"), Criterios{}).material, -900);
    VERIFICAR_IGUAL(materialBlancasMenosNegras(fen("4k3/pp6/8/8/8/8/8/3QK3 b - - 0 1")), 700);
}

PRUEBA(niveles_usan_criterios_distintos) {
    VERIFICAR(!criteriosDeNivel(Nivel::Basico).amenazas);
    VERIFICAR(criteriosDeNivel(Nivel::Medio).amenazas);
    VERIFICAR(!criteriosDeNivel(Nivel::Medio).movilidad);
    const Criterios a = criteriosDeNivel(Nivel::Avanzado);
    VERIFICAR(a.amenazas && a.seguridadRey && a.movilidad && a.control);
}

PRUEBA(amenaza_sobre_dama_indefensa) {
    // El caballo e3 ataca la dama d5, que no tiene defensa: ganancia 900, contada a la mitad.
    const Posicion p = fen("4k3/8/8/3q4/8/4N3/8/4K3 w - - 0 1");
    VERIFICAR_IGUAL(evaluar(p, criteriosDeNivel(Nivel::Medio)).amenazas, 450);
}

PRUEBA(amenaza_horquilla_pierde_la_segunda_pieza) {
    // El caballo c3 ataca la dama d1 (ganancia 900-320) y la torre e2 (500-320), ambas
    // defendidas por el rey. Se salva la dama, pero se pierde la torre: (-180) / 2 = -90.
    const Posicion p = fen("7k/8/8/8/8/2n5/4R3/3QK3 w - - 0 1");
    VERIFICAR_IGUAL(evaluar(p, criteriosDeNivel(Nivel::Medio)).amenazas, -90);
}

PRUEBA(rey_con_escudo_de_peones_esta_mas_seguro) {
    const Posicion protegido = fen("q3k3/8/8/8/8/8/5PPP/6K1 w - - 0 1");
    const Posicion expuesto = fen("q3k3/8/8/8/8/8/PPP5/6K1 w - - 0 1");
    VERIFICAR(evaluar(protegido, TODOS).seguridadRey > evaluar(expuesto, TODOS).seguridadRey);
}

PRUEBA(movilidad_y_control_favorecen_piezas_activas) {
    // Misma material; el caballo blanco centralizado (d4) contra el negro en la esquina (h8).
    const Posicion p = fen("4k2n/8/8/8/3N4/8/8/4K3 w - - 0 1");
    const DesgloseEvaluacion d = evaluar(p, TODOS);
    VERIFICAR_IGUAL(d.material, 0);
    VERIFICAR(d.movilidad > 0);
    VERIFICAR(d.control > 0);
}

PRUEBA(desglose_en_texto) {
    DesgloseEvaluacion d;
    d.material = 300;
    d.amenazas = -50;
    VERIFICAR_IGUAL(d.aTexto(), std::string("material +300, amenazas -50"));
    VERIFICAR_IGUAL(DesgloseEvaluacion{}.aTexto(), std::string("material 0"));
}

PRUEBA(desarrollo_premia_sacar_las_piezas_menores) {
    // Mismo material; las blancas ya sacaron caballos y alfiles, las negras no.
    const Posicion p = fen("rnbqkbnr/pppppppp/8/8/2B1P3/2N2N2/PPPP1PPP/R1BQK2R w KQkq - 0 1");
    const DesgloseEvaluacion d = evaluar(p, TODOS);
    VERIFICAR(d.desarrollo > 0);
    VERIFICAR(!criteriosDeNivel(Nivel::Medio).desarrollo);
}

PRUEBA(desarrollo_castiga_la_dama_temprana) {
    // 1.e3 ... 2.Dh5: la dama sale antes que las menores.
    const Posicion temprana = fen("rnbqkbnr/pppp1ppp/8/4p2Q/8/4P3/PPPP1PPP/RNB1KBNR w KQkq - 0 1");
    const Posicion normal = fen("rnbqkbnr/pppp1ppp/8/4p3/8/4P3/PPPP1PPP/RNBQKBNR w KQkq - 0 1");
    VERIFICAR(evaluar(temprana, TODOS).desarrollo < evaluar(normal, TODOS).desarrollo);
}

PRUEBA(desarrollo_premia_el_enroque) {
    // Mismas piezas; en una el rey blanco está enrocado, en la otra sigue en e1 sin derechos.
    const Posicion enrocado = fen("rnbqkbnr/pppppppp/8/8/8/5N2/PPPPBPPP/RNBQ1RK1 w kq - 0 1");
    const Posicion centro = fen("rnbqkbnr/pppppppp/8/8/8/5N2/PPPPBPPP/RNBQK2R w kq - 0 1");
    VERIFICAR(evaluar(enrocado, TODOS).desarrollo > evaluar(centro, TODOS).desarrollo);
}
