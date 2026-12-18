#include "ajedrez/busqueda.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <limits>

#include "ajedrez/generador.hpp"
#include "ajedrez/notacion.hpp"
#include "ajedrez/partida.hpp"

namespace ajedrez {

namespace {

using Reloj = std::chrono::steady_clock;

constexpr int INFINITO = std::numeric_limits<int>::max() / 2;  // mayor que cualquier valor de mate
constexpr int MAX_QUIESCENCIA = 8;  // semijugadas extra de capturas como máximo [supuesto]
constexpr int MARGEN_DELTA = 200;   // margen de la poda delta en la quiescencia [supuesto]

// Se lanza para salir de la recursión de inmediato cuando se cancela o se acaba el tiempo.
struct BusquedaInterrumpida {};

// --- Ordenamiento de jugadas ---------------------------------------------------------
// Capturas primero: víctima más valiosa con el atacante menos valioso (MVV-LVA). No cambia
// el resultado, solo hace que alfa-beta encuentre antes las buenas jugadas y pode más.
int prioridad(const Posicion& pos, const Movimiento& m) {
    int p = 0;
    if (m.captura) {
        const TipoPieza victima = m.alPaso ? TipoPieza::Peon : pos.en(m.hasta).tipo;
        p += 10000 + 10 * valorPieza(victima) - valorPieza(pos.en(m.desde).tipo);
    }
    if (m.esPromocion()) p += 5000 + valorPieza(m.promocion);
    return p;
}

void ordenar(const Posicion& pos, std::vector<Movimiento>& movs) {
    std::stable_sort(movs.begin(), movs.end(), [&pos](const Movimiento& a, const Movimiento& b) {
        return prioridad(pos, a) > prioridad(pos, b);
    });
}

// Desempate reproducible entre jugadas con el mismo valor: un "dado" que depende de la
// posición y de la jugada. Misma posición -> misma elección; posiciones distintas -> variedad
// (evita que el Modo Demo repita siempre la primera jugada de la lista).
std::uint64_t desempate(ClaveRepeticion clave, const Movimiento& m) {
    std::uint64_t z = clave ^ (static_cast<std::uint64_t>(m.desde * 64 + m.hasta) << 8) ^
                      static_cast<std::uint64_t>(m.promocion);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

// --- Buscador ------------------------------------------------------------------------
class Buscador {
public:
    Buscador(const ConfiguracionBusqueda& cfg, const Detener* detener, Reloj::time_point inicio)
        : cfg_(cfg), detener_(detener), inicio_(inicio) {}

    std::uint64_t nodos() const { return nodos_; }
    // Tras completar la profundidad mínima, el límite de tiempo puede interrumpir la búsqueda.
    void permitirCorteDeTiempo(bool permitir) { cortePorTiempo_ = permitir; }

    // Valor exacto de jugar "m" en la raíz (ventana completa), y la línea que lo justifica.
    int valorRaiz(const Posicion& raiz, const Movimiento& m, int profundidad,
                  const std::vector<ClaveRepeticion>& historial, std::vector<Movimiento>& linea) {
        pila_ = historial;
        const Posicion hija = raiz.aplicar(m);
        pila_.push_back(claveRepeticion(hija));
        std::vector<Movimiento> resto;
        const int v = -negamax(hija, profundidad - 1, -INFINITO, INFINITO, 1, resto);
        linea.assign(1, m);
        linea.insert(linea.end(), resto.begin(), resto.end());
        return v;
    }

    // Valor exacto, para el bando que decide, de la jugada "m" seguida de la defensa "d" del
    // rival; desde ahí se busca con las semijugadas que faltan, igual que en la búsqueda
    // principal. "linea" queda como m, d, réplica propia…
    int valorDefensa(const Posicion& raiz, const Movimiento& m, const Movimiento& d, int profundidad,
                     const std::vector<ClaveRepeticion>& historial, std::vector<Movimiento>& linea) {
        pila_ = historial;
        const Posicion hija = raiz.aplicar(m);
        pila_.push_back(claveRepeticion(hija));
        const Posicion nieta = hija.aplicar(d);
        pila_.push_back(claveRepeticion(nieta));
        std::vector<Movimiento> resto;
        const int v = negamax(nieta, profundidad - 2, -INFINITO, INFINITO, 2, resto);
        linea.assign({m, d});
        linea.insert(linea.end(), resto.begin(), resto.end());
        return v;
    }

private:
    void revisar() {
        ++nodos_;
        if (detener_ && detener_->activo()) throw BusquedaInterrumpida{};
        if (cortePorTiempo_ && cfg_.tiempoMaximoMs > 0 && (nodos_ & 1023) == 0) {
            const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(Reloj::now() - inicio_).count();
            if (ms >= cfg_.tiempoMaximoMs) throw BusquedaInterrumpida{};
        }
    }

    // ¿La posición en la cima de la pila aparece por tercera vez (historial + variante)?
    bool tripleRepeticion() const {
        const ClaveRepeticion actual = pila_.back();
        return std::count(pila_.begin(), pila_.end(), actual) >= 3;
    }

    // Negamax con poda alfa-beta. Devuelve el valor para el bando en turno en "pos" y llena
    // "linea" con la variante principal desde aquí. "ply" = semijugadas desde la raíz.
    int negamax(const Posicion& pos, int profundidad, int alfa, int beta, int ply, std::vector<Movimiento>& linea) {
        revisar();
        linea.clear();

        // Nodos terminales: la variante concluye aquí (sección V del enunciado).
        if (tripleRepeticion()) return 0;
        std::vector<Movimiento> movs = generarLegales(pos);
        if (movs.empty()) return pos.enJaque() ? -(VALOR_MATE - ply) : 0;  // mate o ahogado

        if (profundidad <= 0) {
            if (cfg_.quiescencia) return quiescencia(pos, movs, alfa, beta, ply, 0, linea);
            return evaluar(pos, cfg_.criterios).total();
        }

        ordenar(pos, movs);
        int mejor = -INFINITO;
        std::vector<Movimiento> lineaHija;
        for (const Movimiento& m : movs) {
            const Posicion hija = pos.aplicar(m);
            pila_.push_back(claveRepeticion(hija));
            const int v = -negamax(hija, profundidad - 1, -beta, -alfa, ply + 1, lineaHija);
            pila_.pop_back();
            if (v > mejor) {
                mejor = v;
                linea.assign(1, m);
                linea.insert(linea.end(), lineaHija.begin(), lineaHija.end());
            }
            alfa = std::max(alfa, v);
            if (alfa >= beta) break;  // poda: el rival ya tiene algo mejor en otra rama
        }
        return mejor;
    }

    // Quiescencia: al llegar a la profundidad pedida, no se evalúa a mitad de un intercambio.
    // Se sigue solo con capturas y promociones (o con todas las jugadas si hay jaque) hasta que
    // la posición quede "tranquila". El bando en turno puede además "plantarse" (no capturar)
    // y quedarse con la evaluación estática.
    int quiescencia(const Posicion& pos, const std::vector<Movimiento>& legales, int alfa, int beta, int ply,
                    int extra, std::vector<Movimiento>& linea) {
        linea.clear();
        const bool enJaque = pos.enJaque();
        int mejor = -INFINITO;
        if (!enJaque) {
            mejor = evaluar(pos, cfg_.criterios).total();  // plantarse
            if (mejor >= beta) return mejor;
            alfa = std::max(alfa, mejor);
        }
        if (extra >= MAX_QUIESCENCIA) return enJaque ? evaluar(pos, cfg_.criterios).total() : mejor;

        std::vector<Movimiento> candidatas;
        for (const Movimiento& m : legales) {
            if (enJaque || m.captura || m.esPromocion()) candidatas.push_back(m);
        }
        ordenar(pos, candidatas);

        std::vector<Movimiento> lineaHija;
        for (const Movimiento& m : candidatas) {
            // Poda delta: si ni ganando la pieza capturada (más un margen) se alcanza alfa,
            // esa captura no puede cambiar la decisión. No se aplica en jaque ni al coronar.
            if (!enJaque && !m.esPromocion()) {
                const TipoPieza victima = m.alPaso ? TipoPieza::Peon : pos.en(m.hasta).tipo;
                if (mejor + valorPieza(victima) + MARGEN_DELTA < alfa) continue;
            }
            revisar();
            const Posicion hija = pos.aplicar(m);
            const std::vector<Movimiento> legalesHija = generarLegales(hija);
            int v;
            lineaHija.clear();
            if (legalesHija.empty()) {
                v = hija.enJaque() ? VALOR_MATE - (ply + 1) : 0;  // dimos mate / ahogado
            } else {
                v = -quiescencia(hija, legalesHija, -beta, -alfa, ply + 1, extra + 1, lineaHija);
            }
            if (v > mejor) {
                mejor = v;
                linea.assign(1, m);
                linea.insert(linea.end(), lineaHija.begin(), lineaHija.end());
            }
            alfa = std::max(alfa, v);
            if (alfa >= beta) break;
        }
        return mejor;
    }

    const ConfiguracionBusqueda& cfg_;
    const Detener* detener_;
    Reloj::time_point inicio_;
    bool cortePorTiempo_ = false;
    std::uint64_t nodos_ = 0;
    std::vector<ClaveRepeticion> pila_;  // claves del historial + de la variante en curso
};

// Completa los datos de una alternativa recorriendo su línea: SAN, desglose de la hoja,
// balance de material y si es una combinación o termina en mate/tablas.
void describir(VarianteAnalizada& v, const Posicion& raiz, const std::vector<ClaveRepeticion>& historial,
               const Criterios& criterios) {
    const Color yo = raiz.turno();
    const int signoYo = yo == Color::Blanco ? 1 : -1;
    const int material0 = signoYo * materialBlancasMenosNegras(raiz);

    std::vector<ClaveRepeticion> claves = historial;
    Posicion p = raiz;
    v.lineaSan.clear();
    v.materialMinimo = 0;
    v.entrega = 0;
    std::vector<int> balances;  // balance de material después de cada semijugada de la línea
    for (std::size_t i = 0; i < v.linea.size(); ++i) {
        v.lineaSan.push_back(aSan(p, v.linea[i]));
        p = p.aplicar(v.linea[i]);
        claves.push_back(claveRepeticion(p));
        const int balance = signoYo * materialBlancasMenosNegras(p) - material0;
        balances.push_back(balance);
        if (i == 0) v.balanceInmediato = balance;
        v.materialMinimo = std::min(v.materialMinimo, balance);
        v.materialFinal = balance;

        // Entrega: el rival (semijugadas impares) captura la pieza que el bando que decide acaba
        // de mover, y el bando que decide queda con menos material que antes de moverla. Así no
        // cuenta como entrega un peón que el rival toma en otra parte del tablero.
        if (i % 2 == 1 && v.linea[i].captura && v.linea[i].hasta == v.linea[i - 1].hasta) {
            const int antes = i >= 2 ? balances[i - 2] : 0;
            if (balance - antes <= -100) v.entrega = std::min(v.entrega, balance - antes);
        }
    }
    v.san = v.lineaSan.empty() ? "" : v.lineaSan.front();

    // Desglose al final de la línea, visto por el bando que decide.
    const DesgloseEvaluacion d = evaluar(p, criterios);
    v.hoja = p.turno() == yo ? d : d.negado();

    if (generarLegales(p).empty()) {
        v.final = p.enJaque() ? "mate" : "ahogado";
    } else if (std::count(claves.begin(), claves.end(), claves.back()) >= 3) {
        v.final = "triple repetición";
    }
    // Combinación: se entrega a propósito al menos un peón de material (ver "entrega") y se
    // termina ganando material o dando mate.
    const bool ganaAlFinal = v.materialFinal >= 100 || (esValorDeMate(v.valor) && v.valor > 0);
    v.combinacion = v.entrega <= -100 && ganaAlFinal;
}

std::string conSigno(int valor) { return (valor > 0 ? "+" : "") + std::to_string(valor); }

std::string unir(const std::vector<std::string>& partes, std::size_t desde = 0) {
    std::string t;
    for (std::size_t i = desde; i < partes.size(); ++i) t += (t.empty() ? "" : " ") + partes[i];
    return t;
}

}  // namespace

std::string textoValor(int valor) {
    if (esValorDeMate(valor)) {
        const int n = jugadasHastaMate(valor);
        return n > 0 ? "mate en " + std::to_string(n) : "recibe mate en " + std::to_string(-n);
    }
    return conSigno(valor) + " cp";
}

namespace {

// Todas las respuestas del rival a la jugada elegida, cada una con la réplica propia que
// encontró la búsqueda. Explica, por ejemplo, un mate en dos: "si Txe8, entonces Txe8#".
// Se usa la misma profundidad que alcanzó la decisión, así el valor de la mejor defensa
// coincide con el de la jugada elegida (minimax: el rival elige lo peor para nosotros).
void analizarDefensas(ResultadoBusqueda& r, const Posicion& pos, const std::vector<ClaveRepeticion>& historial,
                      const ConfiguracionBusqueda& cfg, Buscador& buscador, const Detener* detener) {
    const Posicion hija = pos.aplicar(r.mejor);
    std::vector<ClaveRepeticion> claves = historial;
    claves.push_back(claveRepeticion(hija));
    // Si la jugada elegida repite la posición por tercera vez, la variante termina allí.
    if (std::count(claves.begin(), claves.end(), claves.back()) >= 3) return;
    std::vector<Movimiento> respuestas = generarLegales(hija);  // vacío si es mate o ahogado
    ordenar(hija, respuestas);

    buscador.permitirCorteDeTiempo(false);
    try {
        for (const Movimiento& d : respuestas) {
            VarianteAnalizada v;
            v.jugada = r.mejor;
            v.valor = buscador.valorDefensa(pos, r.mejor, d, r.profundidadAlcanzada, historial, v.linea);
            r.defensas.push_back(std::move(v));
        }
    } catch (const BusquedaInterrumpida&) {
        r.cancelada = detener && detener->activo();
        r.defensas.clear();
        return;
    }

    // Primero la mejor defensa para el rival (menor valor para nosotros). En un empate va
    // delante la que aparece en la línea esperada de la jugada elegida.
    const Movimiento esperada = r.alternativas.front().linea.size() >= 2 ? r.alternativas.front().linea[1] : Movimiento{};
    const ClaveRepeticion claveHija = claves.back();
    std::stable_sort(r.defensas.begin(), r.defensas.end(),
                     [&](const VarianteAnalizada& a, const VarianteAnalizada& b) {
                         if (a.valor != b.valor) return a.valor < b.valor;
                         const bool ae = a.linea[1] == esperada, be = b.linea[1] == esperada;
                         if (ae != be) return ae;
                         return desempate(claveHija, a.linea[1]) < desempate(claveHija, b.linea[1]);
                     });
    for (VarianteAnalizada& v : r.defensas) describir(v, pos, historial, cfg.criterios);
}

}  // namespace

// =======================================================================================

ConfiguracionBusqueda configuracionDeNivel(Nivel n) {
    ConfiguracionBusqueda c;
    c.nivel = n;
    c.criterios = criteriosDeNivel(n);
    switch (n) {
        case Nivel::Basico:
            c.profundidad = c.profundidadMaxima = 1;
            break;
        case Nivel::Medio:
            c.profundidad = c.profundidadMaxima = 2;
            break;
        case Nivel::Avanzado:
            c.profundidad = c.profundidadMaxima = 3;
            c.quiescencia = true;
            break;
    }
    return c;
}

int jugadasHastaMate(int valor) {
    if (!esValorDeMate(valor)) return 0;
    const int semijugadas = VALOR_MATE - std::abs(valor);
    const int jugadas = (semijugadas + 1) / 2;
    return valor > 0 ? jugadas : -jugadas;
}

ResultadoBusqueda buscar(const Posicion& pos, const std::vector<ClaveRepeticion>& historialPartida,
                         const ConfiguracionBusqueda& cfg, const Detener* detener) {
    const auto inicio = Reloj::now();
    ResultadoBusqueda r;
    r.nivel = cfg.nivel;
    r.bando = pos.turno();

    // Si no se pasó historial, la posición actual cuenta como su primera aparición.
    std::vector<ClaveRepeticion> historial = historialPartida;
    if (historial.empty()) historial.push_back(claveRepeticion(pos));

    std::vector<Movimiento> raiz = generarLegales(pos);
    if (raiz.empty()) return r;  // mate o ahogado: no hay nada que decidir
    ordenar(pos, raiz);
    const ClaveRepeticion claveRaiz = historial.back();

    Buscador buscador(cfg, detener, inicio);
    const int profundidadMinima = std::max(1, cfg.profundidad);
    const int profundidadMaxima = std::max(profundidadMinima, cfg.profundidadMaxima);

    // Profundización iterativa: 1, 2, ..., máxima. Cada iteración completa reemplaza a la
    // anterior. Las iteraciones hasta la profundidad mínima siempre se completan (salvo que
    // se cancele); las siguientes se interrumpen si se acaba el tiempo.
    for (int profundidad = 1; profundidad <= profundidadMaxima; ++profundidad) {
        buscador.permitirCorteDeTiempo(profundidad > profundidadMinima);
        std::vector<VarianteAnalizada> alternativas;
        try {
            for (const Movimiento& m : raiz) {
                VarianteAnalizada v;
                v.jugada = m;
                v.valor = buscador.valorRaiz(pos, m, profundidad, historial, v.linea);
                alternativas.push_back(std::move(v));
            }
        } catch (const BusquedaInterrumpida&) {
            r.cancelada = detener && detener->activo();
            break;  // se conserva la última iteración completa
        }

        // De mejor a peor; empates resueltos con el desempate reproducible.
        std::stable_sort(alternativas.begin(), alternativas.end(),
                         [claveRaiz](const VarianteAnalizada& a, const VarianteAnalizada& b) {
                             if (a.valor != b.valor) return a.valor > b.valor;
                             return desempate(claveRaiz, a.jugada) < desempate(claveRaiz, b.jugada);
                         });
        r.alternativas = std::move(alternativas);
        r.profundidadAlcanzada = profundidad;

        // Mate encontrado: si el mate llega dentro de las semijugadas ya revisadas COMPLETAS
        // (todas las jugadas de ambos bandos), es el más corto posible y buscar más profundo no
        // lo mejora; la variante concluye en el mate. Si solo lo vio la quiescencia (que sigue
        // únicamente capturas), se sigue profundizando hasta la profundidad mínima.
        const int mejorValor = r.alternativas.front().valor;
        if (mejorValor >= UMBRAL_MATE && VALOR_MATE - mejorValor <= profundidad) break;
    }

    r.nodos = buscador.nodos();
    r.segundos = std::chrono::duration<double>(Reloj::now() - inicio).count();
    if (r.alternativas.empty()) return r;  // cancelada antes de completar la primera iteración

    for (VarianteAnalizada& v : r.alternativas) describir(v, pos, historial, cfg.criterios);
    r.hayJugada = true;
    r.mejor = r.alternativas.front().jugada;
    r.mejorSan = r.alternativas.front().san;
    r.valor = r.alternativas.front().valor;
    if (!r.cancelada && r.profundidadAlcanzada >= 2) {
        analizarDefensas(r, pos, historial, cfg, buscador, detener);
    }
    return r;
}

ResultadoBusqueda buscar(const Partida& partida, Nivel nivel, const Detener* detener) {
    return buscar(partida.posicion(), partida.historial(), configuracionDeNivel(nivel), detener);
}

std::string ResultadoBusqueda::explicacion(std::size_t maxAlternativas) const {
    const ConfiguracionBusqueda cfg = configuracionDeNivel(nivel);
    std::string t = "Nivel " + std::string(nombreNivel(nivel)) + " (" + std::to_string(cfg.profundidad) +
                    " semijugada" + (cfg.profundidad > 1 ? "s" : "") + "; criterios: material";
    if (cfg.criterios.amenazas) t += ", amenazas";
    if (cfg.criterios.seguridadRey) t += ", seguridad del rey";
    if (cfg.criterios.movilidad) t += ", movilidad";
    if (cfg.criterios.control) t += ", control del tablero";
    if (cfg.criterios.desarrollo) t += ", desarrollo de piezas";
    if (cfg.quiescencia) t += "; sigue las capturas en las hojas";
    t += ")\n";

    char linea[160];
    std::snprintf(linea, sizeof linea, "Juegan las %s. Profundidad: %d. Posiciones analizadas: %llu. Tiempo: %.3f s.\n",
                  nombreColor(bando), profundidadAlcanzada, static_cast<unsigned long long>(nodos), segundos);
    t += linea;
    if (hayJugada && profundidadAlcanzada < cfg.profundidad && valor >= UMBRAL_MATE) {
        t += "Se encontró un mate antes de la profundidad del nivel: la variante concluye en el mate "
             "y no hace falta seguir buscando.\n";
    }
    if (cancelada) t += "Cálculo cancelado: este resultado no debe jugarse.\n";
    if (!hayJugada) return t + "No hay jugadas legales.\n";

    t += "Elegida: " + mejorSan + " (" + textoValor(valor) + ")\n";
    t += "Por qué: " + porQue() + "\n";
    t += "Alternativas (valor para el bando que juega; línea esperada; evaluación al final):\n";
    std::size_t i = 0;
    for (const VarianteAnalizada& v : alternativas) {
        if (maxAlternativas > 0 && i >= maxAlternativas) {
            t += "  ... y " + std::to_string(alternativas.size() - i) + " más.\n";
            break;
        }
        ++i;
        t += "  " + std::to_string(i) + ". " + v.san + "  [" + textoValor(v.valor) + "]  " + unir(v.lineaSan);
        t += "  | " + v.hoja.aTexto();
        if (v.balanceInmediato != 0) t += " | balance inmediato " + conSigno(v.balanceInmediato);
        if (!v.final.empty()) t += " | termina en " + v.final;
        if (v.combinacion) t += " | COMBINACIÓN (entrega " + conSigno(v.entrega) + ")";
        t += "\n";
    }

    if (!defensas.empty()) {
        t += "Defensas del rival a " + mejorSan + " (respuesta; réplica propia; valor):\n";
        i = 0;
        for (const VarianteAnalizada& v : defensas) {
            if (maxAlternativas > 0 && i >= maxAlternativas) {
                t += "  ... y " + std::to_string(defensas.size() - i) + " más.\n";
                break;
            }
            ++i;
            const std::string replica = unir(v.lineaSan, 2);
            t += "  " + std::to_string(i) + ". " + v.lineaSan[1] + "  " + (replica.empty() ? "-" : replica) +
                 "  [" + textoValor(v.valor) + "]";
            if (!v.final.empty()) t += " | termina en " + v.final;
            t += "\n";
        }
    }
    return t;
}

std::string ResultadoBusqueda::porQue() const {
    if (!hayJugada) return "No hay jugadas legales: no hay nada que decidir.";
    const VarianteAnalizada& e = alternativas.front();
    const bool daMate = esValorDeMate(valor) && valor > 0;
    std::string t;

    if (daMate) {
        t = e.san + " fuerza " + textoValor(valor) + ": " + unir(e.lineaSan) + ".";
        const auto conMate = static_cast<std::size_t>(std::count_if(
            defensas.begin(), defensas.end(), [](const VarianteAnalizada& d) { return esValorDeMate(d.valor) && d.valor > 0; }));
        if (defensas.size() == 1 && conMate == 1) {
            t += " El rival tiene una sola respuesta legal, " + defensas.front().lineaSan[1] + ", y termina en mate.";
        } else if (!defensas.empty() && conMate == defensas.size()) {
            t += " El rival tiene " + std::to_string(defensas.size()) +
                 " respuestas legales y todas terminan en mate (ver las defensas).";
        }
        if (e.combinacion) t += " Es una combinación: entrega " + std::to_string(-e.entrega) + " cp de material y gana con el mate.";
    } else {
        t = "Se eligió " + e.san + " (" + textoValor(valor) + ") porque es la de mayor valor entre las " +
            std::to_string(alternativas.size()) + " jugadas legales analizadas.";
        if (alternativas.size() > 1) {
            const VarianteAnalizada& s = alternativas[1];
            if (s.valor == valor) {
                t += " Empata con " + s.san + "; el empate se resuelve de forma reproducible (misma posición, misma jugada).";
            } else {
                t += " La siguiente, " + s.san + ", vale " + textoValor(s.valor) + ".";
            }
        }
        if (e.combinacion) {
            t += " Es una combinación: entrega " + std::to_string(-e.entrega) + " cp y termina con " + conSigno(e.materialFinal) +
                 " cp de material.";
        }
    }

    if (profundidadAlcanzada <= 1) {
        // Básico: solo el material justo después de la propia jugada.
        t += " Con una semijugada se compara el material justo después de cada jugada: " + e.san;
        t += e.balanceInmediato > 0   ? " gana " + conSigno(e.balanceInmediato) + " cp"
             : e.balanceInmediato < 0 ? " pierde " + std::to_string(-e.balanceInmediato) + " cp"
                                      : " no cambia el material";
        const VarianteAnalizada* otra = nullptr;
        for (std::size_t i = 1; i < alternativas.size(); ++i) {
            const VarianteAnalizada& v = alternativas[i];
            if (v.balanceInmediato > 0 && (!otra || v.balanceInmediato > otra->balanceInmediato)) otra = &v;
        }
        t += otra ? "; la mejor otra captura, " + otra->san + ", gana " + conSigno(otra->balanceInmediato) + " cp." : ".";
        return t;
    }

    // Medio y Avanzado: la respuesta del rival entra en la cuenta.
    if (!daMate && e.lineaSan.size() >= 2) {
        t += " Respuesta prevista del rival: " + e.lineaSan[1] + "; balance de material al final de la línea: " +
             conSigno(e.materialFinal) + " cp.";
    }
    // Capturas descartadas: ganan material de inmediato, pero la respuesta del rival (y lo que
    // sigue en la línea) se lleva ese beneficio.
    std::vector<const VarianteAnalizada*> perdidas;
    for (std::size_t i = 1; i < alternativas.size(); ++i) {
        const VarianteAnalizada& v = alternativas[i];
        if (v.balanceInmediato > 0 && v.lineaSan.size() >= 2 && v.materialFinal < v.balanceInmediato && v.valor < valor) {
            perdidas.push_back(&v);
        }
    }
    std::stable_sort(perdidas.begin(), perdidas.end(), [](const VarianteAnalizada* a, const VarianteAnalizada* b) {
        return a->balanceInmediato > b->balanceInmediato;
    });
    for (std::size_t i = 0; i < perdidas.size() && i < 2; ++i) {
        const VarianteAnalizada& v = *perdidas[i];
        t += " Se descartó " + v.san + " (" + textoValor(v.valor) + "): gana " + conSigno(v.balanceInmediato) +
             " cp de inmediato, pero tras " + unir(v.lineaSan, 1) + " el balance de material queda en " +
             conSigno(v.materialFinal) + " cp.";
    }
    return t;
}

}  // namespace ajedrez
