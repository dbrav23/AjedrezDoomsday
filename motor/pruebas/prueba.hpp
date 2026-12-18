// Mini marco de pruebas, sin dependencias externas (se compila igual en la PC y en la Pi).
//
// Uso:
//   PRUEBA(nombre_de_la_prueba) {
//       VERIFICAR(condicion);
//       VERIFICAR_IGUAL(valor_obtenido, valor_esperado);
//   }
// El ejecutable corre todas las pruebas; con un argumento corre solo las que contienen ese
// texto en el nombre (p. ej. `pruebas_motor perft`).
#pragma once

#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace prueba {

struct Caso {
    std::string nombre;
    std::function<void()> cuerpo;
};

inline std::vector<Caso>& registro() {
    static std::vector<Caso> casos;
    return casos;
}

inline int& fallosDelCasoActual() {
    static int fallos = 0;
    return fallos;
}

struct Registrar {
    Registrar(const char* nombre, std::function<void()> cuerpo) {
        registro().push_back({nombre, std::move(cuerpo)});
    }
};

inline void reportarFallo(const char* archivo, int linea, const std::string& detalle) {
    ++fallosDelCasoActual();
    std::cerr << "    FALLO " << archivo << ":" << linea << ": " << detalle << "\n";
}

}  // namespace prueba

#define PRUEBA_CONCAT_(a, b) a##b
#define PRUEBA_CONCAT(a, b) PRUEBA_CONCAT_(a, b)

#define PRUEBA(nombre)                                                              \
    static void nombre();                                                           \
    static const prueba::Registrar PRUEBA_CONCAT(registro_, nombre){#nombre, nombre}; \
    static void nombre()

#define VERIFICAR(condicion)                                                        \
    do {                                                                            \
        if (!(condicion)) prueba::reportarFallo(__FILE__, __LINE__, "VERIFICAR(" #condicion ")"); \
    } while (0)

#define VERIFICAR_IGUAL(obtenido, esperado)                                         \
    do {                                                                            \
        const auto& o_ = (obtenido);                                                \
        const auto& e_ = (esperado);                                                \
        if (!(o_ == e_)) {                                                          \
            std::ostringstream detalle_;                                            \
            detalle_ << #obtenido << " = " << o_ << ", se esperaba " << e_;         \
            prueba::reportarFallo(__FILE__, __LINE__, detalle_.str());              \
        }                                                                           \
    } while (0)
