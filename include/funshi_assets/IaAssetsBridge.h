/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
// Puente opcional hacia el worker headless de FunshiEngineAI (`--asset-worker`),
// descubierto mediante `<FUNSHI_HOME>/registry/ai.json`.
// Se compila cuando `FUNSHI_ASSETS_ENABLE_AI=ON`.
#ifndef FUNSHI_ASSETS_IA_ASSETS_BRIDGE_H
#define FUNSHI_ASSETS_IA_ASSETS_BRIDGE_H

#include <nlohmann/json.hpp>

#include <filesystem>
#include <string>
#include <vector>

namespace funshi::assets {

struct RegistroWorkerAi {
    std::string version;
    std::string executable;
    std::string command;
    std::vector<std::string> args;
    std::string transport;
    std::vector<std::string> capabilities;
};

// Devuelve true si la biblioteca fue compilada con FUNSHI_ASSETS_ENABLE_AI=ON.
bool soporteIaHabilitado();

// Lee `<funshiHome>/registry/ai.json` y valida que anuncie `--asset-worker` por jsonl-stdio.
bool descubrirWorkerAi(const std::filesystem::path& funshiHome,
                       RegistroWorkerAi& salida, std::string& error);

// Envia una solicitud JSONL unica al worker de FunshiEngineAI y devuelve el campo `result`.
nlohmann::json invocarWorkerAiJsonl(const RegistroWorkerAi& worker,
                                    const std::string& comando,
                                    const nlohmann::json& args,
                                    std::string& error);

// Genera un sprite PNG de pixel art delegando en FunshiEngineAI (`mode`: agent|diffusion|hybrid).
nlohmann::json generarPixelArtConIa(const std::filesystem::path& destinoPng,
                                    const nlohmann::json& spec,
                                    std::string& error);

}  // namespace funshi::assets

namespace funshi::recursos {
using namespace funshi::assets;
}  // namespace funshi::recursos

#endif  // FUNSHI_ASSETS_IA_ASSETS_BRIDGE_H
