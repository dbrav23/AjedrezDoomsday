#include <chrono>
#include <cstring>

#include "prueba.hpp"

int main(int argc, char** argv) {
    const char* filtro = argc > 1 ? argv[1] : nullptr;
    int ejecutadas = 0;
    int fallidas = 0;
    for (const prueba::Caso& caso : prueba::registro()) {
        if (filtro && caso.nombre.find(filtro) == std::string::npos) continue;
        prueba::fallosDelCasoActual() = 0;
        const auto inicio = std::chrono::steady_clock::now();
        caso.cuerpo();
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::steady_clock::now() - inicio).count();
        const bool ok = prueba::fallosDelCasoActual() == 0;
        std::cout << (ok ? "[ OK ] " : "[FALLA] ") << caso.nombre << " (" << ms << " ms)\n";
        ++ejecutadas;
        if (!ok) ++fallidas;
    }
    std::cout << "\n" << ejecutadas - fallidas << " de " << ejecutadas << " pruebas correctas.\n";
    return fallidas == 0 && ejecutadas > 0 ? 0 : 1;
}
