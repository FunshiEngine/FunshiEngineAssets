/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
// Utilidades compartidas por las pruebas del CLI y del puente IA.
#ifndef FUNSHI_ASSETS_TESTS_COMUN_H
#define FUNSHI_ASSETS_TESTS_COMUN_H

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#ifndef _WIN32
#include <sys/wait.h>
#endif

namespace funshi::assets::pruebas {

namespace fs = std::filesystem;

inline int& contadorFallos() {
    static int fallos = 0;
    return fallos;
}

inline void check(bool condicion, const std::string& descripcion) {
    std::cout << (condicion ? "[ ok ] " : "[FALLO] ") << descripcion << "\n";
    if (!condicion) ++contadorFallos();
}

inline int terminar(const char* nombreSuite) {
    if (contadorFallos() > 0) {
        std::cerr << contadorFallos() << " pruebas de " << nombreSuite << " fallaron.\n";
        return 1;
    }
    std::cout << "Todas las pruebas de " << nombreSuite << " pasaron.\n";
    return 0;
}

struct CarpetaTemporal {
    fs::path ruta;
    explicit CarpetaTemporal(const std::string& prefijo) {
        const auto ticks = std::chrono::steady_clock::now().time_since_epoch().count();
        ruta = fs::temp_directory_path() / (prefijo + "_" + std::to_string(ticks));
        fs::create_directories(ruta);
    }
    ~CarpetaTemporal() {
        std::error_code ec;
        fs::remove_all(ruta, ec);
    }
    CarpetaTemporal(const CarpetaTemporal&) = delete;
    CarpetaTemporal& operator=(const CarpetaTemporal&) = delete;
};

// Variables de entorno: los procesos hijos (std::system) las heredan.
inline void fijarEntorno(const char* nombre, const std::string& valor) {
#ifdef _WIN32
    _putenv_s(nombre, valor.c_str());
#else
    setenv(nombre, valor.c_str(), 1);
#endif
}

inline void borrarEntorno(const char* nombre) {
#ifdef _WIN32
    _putenv_s(nombre, "");
#else
    unsetenv(nombre);
#endif
}

inline std::string comillas(const fs::path& p) { return "\"" + p.string() + "\""; }

// Ejecuta una orden de shell y devuelve el codigo de salida del proceso.
inline int ejecutar(std::string orden) {
#ifdef _WIN32
    // cmd.exe /c quita la primera y la ultima comilla cuando la orden empieza
    // con comillas y tiene mas de dos: un par extra alrededor de toda la orden
    // deja intactas las rutas entre comillas.
    orden = "\"" + orden + "\"";
    return std::system(orden.c_str());
#else
    const int estado = std::system(orden.c_str());
    if (estado == -1) return -1;
    return WIFEXITED(estado) ? WEXITSTATUS(estado) : -1;
#endif
}

inline std::string leerArchivo(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    std::ostringstream os;
    os << f.rdbuf();
    return os.str();
}

inline void escribirArchivo(const fs::path& p, const std::string& contenido) {
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    f << contenido;
}

}  // namespace funshi::assets::pruebas

#endif  // FUNSHI_ASSETS_TESTS_COMUN_H
