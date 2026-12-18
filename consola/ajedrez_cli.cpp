// Herramienta de consola para probar el motor sin la interfaz gráfica.
//
// Uso:
//   ajedrez_cli perft <profundidad> [FEN]   cuenta posiciones (verifica el generador y mide velocidad)
//   ajedrez_cli divide <profundidad> [FEN]  perft desglosado por jugada (para depurar)
//   ajedrez_cli movs [FEN]                  lista las jugadas legales
//   ajedrez_cli tablero [FEN]               dibuja el tablero en texto
//   ajedrez_cli partida                     juega en consola escribiendo jugadas (e4, Cf3, O-O, e2e4)
//   ajedrez_cli analizar <nivel> [FEN]      muestra cómo decide el motor (nivel: basico|medio|avanzado)
//   ajedrez_cli demo <nivelB> <nivelN> [max_jugadas] [FEN]   el motor juega con ambos bandos
#include <algorithm>
#include <chrono>
#include <iostream>
#include <string>

#include "ajedrez/busqueda.hpp"
#include "ajedrez/generador.hpp"
#include "ajedrez/notacion.hpp"
#include "ajedrez/partida.hpp"
#include "ajedrez/posicion.hpp"

using namespace ajedrez;

namespace {

void dibujar(const Posicion& p) {
    for (int fila = 7; fila >= 0; --fila) {
        std::cout << (fila + 1) << "  ";
        for (int col = 0; col < 8; ++col) std::cout << letraFen(p.en(crearCasilla(col, fila))) << ' ';
        std::cout << '\n';
    }
    std::cout << "   a b c d e f g h\n"
              << "Turno: " << nombreColor(p.turno()) << (p.enJaque() ? " (en jaque)" : "") << '\n'
              << "FEN: " << p.aFen() << '\n';
}

bool leerPosicion(int argc, char** argv, int indice, Posicion& p) {
    if (argc <= indice) {
        p = Posicion::inicial();
        return true;
    }
    std::string fen;
    for (int i = indice; i < argc; ++i) fen += std::string(argv[i]) + ' ';
    const LecturaFen r = Posicion::desdeFen(fen);
    if (!r.ok()) {
        std::cerr << "FEN inválido: " << r.error << '\n';
        return false;
    }
    p = *r.posicion;
    return true;
}

int ayuda() {
    std::cerr << "Uso: ajedrez_cli perft|divide <profundidad> [FEN]\n"
                 "     ajedrez_cli movs|tablero [FEN]\n"
                 "     ajedrez_cli partida\n"
                 "     ajedrez_cli analizar <basico|medio|avanzado> [FEN]\n"
                 "     ajedrez_cli demo <nivel_blancas> <nivel_negras> [max_jugadas] [FEN]\n";
    return 1;
}

bool leerNivel(const std::string& texto, Nivel& nivel) {
    if (texto == "basico" || texto == "1") nivel = Nivel::Basico;
    else if (texto == "medio" || texto == "2") nivel = Nivel::Medio;
    else if (texto == "avanzado" || texto == "3") nivel = Nivel::Avanzado;
    else {
        std::cerr << "Nivel desconocido: " << texto << " (use basico, medio o avanzado)\n";
        return false;
    }
    return true;
}

// Modo Demo en consola: el motor juega con ambos bandos hasta el final de la partida.
int demo(Nivel blancas, Nivel negras, int maxJugadas, const Posicion& inicial) {
    Partida partida(inicial);
    double segundosMaximo = 0.0;
    while (!partida.terminada() && static_cast<int>(partida.jugadas().size()) < 2 * maxJugadas) {
        const Nivel nivel = partida.posicion().turno() == Color::Blanco ? blancas : negras;
        const ResultadoBusqueda r = buscar(partida, nivel);
        if (!r.hayJugada) break;
        segundosMaximo = std::max(segundosMaximo, r.segundos);
        const int numero = partida.posicion().numeroJugada();
        const bool juegaBlanco = partida.posicion().turno() == Color::Blanco;
        partida.jugar(r.mejor);
        std::cout << (juegaBlanco ? std::to_string(numero) + ". " : std::to_string(numero) + "... ")
                  << r.mejorSan << "   (" << nombreNivel(nivel) << ", " << r.valor << " cp, " << r.nodos
                  << " posiciones, " << r.segundos << " s)\n";
    }
    dibujar(partida.posicion());
    std::cout << "Resultado: " << descripcionEstado(partida.estado());
    if (partida.ganador()) std::cout << ", ganan las " << nombreColor(*partida.ganador());
    std::cout << "\nTiempo máximo de una decisión: " << segundosMaximo << " s\n";
    return 0;
}

int partidaEnConsola() {
    Partida partida;
    std::string entrada;
    while (!partida.terminada()) {
        dibujar(partida.posicion());
        std::cout << "Jugada (ej. e2e4, e7e8q; 'salir'): ";
        if (!std::getline(std::cin, entrada) || entrada == "salir") return 0;
        if (!partida.jugarTexto(entrada)) std::cout << "Jugada ilegal o ambigua.\n";
    }
    dibujar(partida.posicion());
    std::cout << "Fin: " << descripcionEstado(partida.estado());
    if (partida.ganador()) std::cout << ", ganan las " << nombreColor(*partida.ganador());
    std::cout << '\n';
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return ayuda();
    const std::string orden = argv[1];
    Posicion p;

    if (orden == "perft" || orden == "divide") {
        if (argc < 3) return ayuda();
        const int profundidad = std::stoi(argv[2]);
        if (!leerPosicion(argc, argv, 3, p)) return 1;
        const auto inicio = std::chrono::steady_clock::now();
        std::uint64_t total = 0;
        if (orden == "divide") {
            for (const Movimiento& m : generarLegales(p)) {
                const std::uint64_t n = perft(p.aplicar(m), profundidad - 1);
                std::cout << m.aTexto() << ": " << n << '\n';
                total += n;
            }
        } else {
            total = perft(p, profundidad);
        }
        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - inicio).count();
        std::cout << "perft(" << profundidad << ") = " << total << "  [" << s << " s, "
                  << (s > 0 ? static_cast<double>(total) / s / 1e6 : 0.0) << " M posiciones/s]\n";
        return 0;
    }
    if (orden == "movs") {
        if (!leerPosicion(argc, argv, 2, p)) return 1;
        const auto movs = generarLegales(p);
        for (const Movimiento& m : movs) std::cout << m.aTexto() << (m.captura ? " (captura)" : "") << '\n';
        std::cout << movs.size() << " jugadas legales\n";
        return 0;
    }
    if (orden == "tablero") {
        if (!leerPosicion(argc, argv, 2, p)) return 1;
        dibujar(p);
        return 0;
    }
    if (orden == "partida") return partidaEnConsola();
    if (orden == "analizar") {
        Nivel nivel;
        if (argc < 3 || !leerNivel(argv[2], nivel) || !leerPosicion(argc, argv, 3, p)) return ayuda();
        dibujar(p);
        std::cout << '\n' << buscar(p, {}, configuracionDeNivel(nivel)).explicacion();
        return 0;
    }
    if (orden == "demo") {
        Nivel blancas, negras;
        if (argc < 4 || !leerNivel(argv[2], blancas) || !leerNivel(argv[3], negras)) return ayuda();
        const int maxJugadas = argc > 4 ? std::stoi(argv[4]) : 100;
        if (!leerPosicion(argc, argv, 5, p)) return 1;
        return demo(blancas, negras, maxJugadas, p);
    }
    return ayuda();
}
