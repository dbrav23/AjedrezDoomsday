#include "ajedrez/repeticion.hpp"

#include <array>

#include "ajedrez/generador.hpp"

namespace ajedrez {

namespace {

// Tabla de números aleatorios fijos. Se generan con SplitMix64 y semilla constante, así la
// clave de una posición es la misma en cada ejecución (útil para depurar y para pruebas).
struct TablaZobrist {
    std::array<std::uint64_t, 2 * 6 * 64> piezas{};  // [color][tipo-1][casilla]
    std::uint64_t turnoNegro = 0;
    std::array<std::uint64_t, 16> enroques{};  // una por combinación de los 4 bits
    std::array<std::uint64_t, 8> alPaso{};     // una por columna

    TablaZobrist() {
        std::uint64_t estado = 0x5EED0000C0FFEEULL;
        auto siguiente = [&estado]() {
            std::uint64_t z = (estado += 0x9E3779B97F4A7C15ULL);
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
            return z ^ (z >> 31);
        };
        for (auto& v : piezas) v = siguiente();
        turnoNegro = siguiente();
        for (auto& v : enroques) v = siguiente();
        for (auto& v : alPaso) v = siguiente();
    }
};

const TablaZobrist& tabla() {
    static const TablaZobrist t;  // se construye una sola vez (seguro entre hilos en C++11+)
    return t;
}

}  // namespace

ClaveRepeticion claveRepeticion(const Posicion& pos) {
    const TablaZobrist& z = tabla();
    ClaveRepeticion clave = 0;
    for (Casilla c = 0; c < 64; ++c) {
        const Pieza p = pos.en(c);
        if (p.vacia()) continue;
        const int indice = (static_cast<int>(p.color) * 6 + (static_cast<int>(p.tipo) - 1)) * 64 + c;
        clave ^= z.piezas[static_cast<std::size_t>(indice)];
    }
    if (pos.turno() == Color::Negro) clave ^= z.turnoNegro;
    clave ^= z.enroques[pos.enroques()];
    if (hayAlPasoLegal(pos)) clave ^= z.alPaso[static_cast<std::size_t>(columnaDe(pos.alPaso()))];
    return clave;
}

}  // namespace ajedrez
