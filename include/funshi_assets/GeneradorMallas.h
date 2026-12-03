/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
// Generador parametrico de mallas 3D (.obj) con primitivas limpias y composicion multi-parte.
#ifndef FUNSHI_ASSETS_GENERADOR_MALLAS_H
#define FUNSHI_ASSETS_GENERADOR_MALLAS_H

#include <nlohmann/json.hpp>

#include <filesystem>
#include <string>

namespace funshi::assets {

struct ResumenMallaGenerada {
    int vertices = 0;
    int triangulos = 0;
    int partes = 0;
};

// Genera un archivo .obj a partir de una primitiva simple o una lista `parts`.
// Primitivas soportadas: "box", "ramp"/"wedge", "cylinder", "capsule", "sphere", "arch".
bool crearMallaObj(const std::filesystem::path& destino, const nlohmann::json& spec,
                   ResumenMallaGenerada& resumen, std::string& error);

}  // namespace funshi::assets

namespace funshi::recursos {
using namespace funshi::assets;
}  // namespace funshi::recursos

#endif  // FUNSHI_ASSETS_GENERADOR_MALLAS_H
