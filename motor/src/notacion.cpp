#include "ajedrez/notacion.hpp"

#include <vector>

#include "ajedrez/generador.hpp"

namespace ajedrez {

std::string letraEspanol(TipoPieza t) {
    switch (t) {
        case TipoPieza::Rey: return "R";
        case TipoPieza::Dama: return "D";
        case TipoPieza::Torre: return "T";
        case TipoPieza::Alfil: return "A";
        case TipoPieza::Caballo: return "C";
        case TipoPieza::Peon:
        case TipoPieza::Ninguna: break;
    }
    return "";
}

std::string aSan(const Posicion& pos, const Movimiento& m) {
    std::string san;
    const Pieza pieza = pos.en(m.desde);

    if (m.enroque) {
        san = columnaDe(m.hasta) == 6 ? "O-O" : "O-O-O";
    } else if (pieza.tipo == TipoPieza::Peon) {
        // Peón: la columna de origen solo se escribe al capturar ("exd5").
        if (m.captura) {
            san += static_cast<char>('a' + columnaDe(m.desde));
            san += 'x';
        }
        san += nombreCasilla(m.hasta);
        if (m.esPromocion()) san += "=" + letraEspanol(m.promocion);
    } else {
        san = letraEspanol(pieza.tipo);
        // Desambiguación: ¿otra pieza igual puede llegar a la misma casilla?
        bool hayOtra = false, mismaColumna = false, mismaFila = false;
        for (const Movimiento& otro : generarLegales(pos)) {
            if (otro.hasta != m.hasta || otro.desde == m.desde) continue;
            if (pos.en(otro.desde) != pieza) continue;
            hayOtra = true;
            if (columnaDe(otro.desde) == columnaDe(m.desde)) mismaColumna = true;
            if (filaDe(otro.desde) == filaDe(m.desde)) mismaFila = true;
        }
        if (hayOtra) {
            if (!mismaColumna) {
                san += static_cast<char>('a' + columnaDe(m.desde));          // "Cbd2"
            } else if (!mismaFila) {
                san += static_cast<char>('1' + filaDe(m.desde));             // "T1e2"
            } else {
                san += nombreCasilla(m.desde);                               // "Dh4e1"
            }
        }
        if (m.captura) san += 'x';
        san += nombreCasilla(m.hasta);
    }

    // Jaque o mate después de la jugada.
    const Posicion despues = pos.aplicar(m);
    if (despues.enJaque()) san += generarLegales(despues).empty() ? "#" : "+";
    return san;
}

namespace {

// Deja solo lo esencial para comparar: sin espacios, sin anotaciones ni marcas de jaque,
// con "0" convertido en "O" (enroques escritos con ceros).
std::string normalizar(std::string_view texto) {
    std::string r;
    for (char ch : texto) {
        if (ch == ' ' || ch == '+' || ch == '#' || ch == '!' || ch == '?') continue;
        r += ch == '0' ? 'O' : ch;
    }
    // "a.p." o "e.p." (al paso) se ignoran.
    for (const char* sufijo : {"a.p.", "e.p.", "ap", "ep"}) {
        const std::string s = sufijo;
        if (r.size() > s.size() && r.compare(r.size() - s.size(), s.size(), s) == 0) {
            r.erase(r.size() - s.size());
            break;
        }
    }
    return r;
}

// Versión "tolerante": además quita la "x" de captura y el "=" de la promoción.
std::string relajar(const std::string& texto) {
    std::string r;
    for (char ch : texto) {
        if (ch != 'x' && ch != '=') r += ch;
    }
    return r;
}

}  // namespace

std::optional<Movimiento> leerJugada(const Posicion& pos, std::string_view texto) {
    // 1) Notación de coordenadas ("g1f3", "e7e8q").
    if (const auto coord = Movimiento::desdeTexto(normalizar(texto))) {
        if (const auto legal = buscarLegal(pos, coord->desde, coord->hasta, coord->promocion)) return legal;
    }

    // 2) Notación algebraica: se compara con la SAN de cada jugada legal.
    const std::string buscado = normalizar(texto);
    if (buscado.empty()) return std::nullopt;
    std::vector<Movimiento> exactas, tolerantes;
    for (const Movimiento& m : generarLegales(pos)) {
        const std::string san = normalizar(aSan(pos, m));
        if (san == buscado) exactas.push_back(m);
        if (relajar(san) == relajar(buscado)) tolerantes.push_back(m);
    }
    if (exactas.size() == 1) return exactas.front();
    if (exactas.empty() && tolerantes.size() == 1) return tolerantes.front();
    return std::nullopt;  // ilegal o ambigua
}

}  // namespace ajedrez
