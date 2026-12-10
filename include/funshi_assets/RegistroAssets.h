/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
// Resolucion de FUNSHI_HOME y registro atomico de FunshiAssets en el ecosistema.
#ifndef FUNSHI_ASSETS_REGISTRO_ASSETS_H
#define FUNSHI_ASSETS_REGISTRO_ASSETS_H

#include <filesystem>
#include <string>

namespace funshi::assets {

// Resuelve FUNSHI_HOME segun el contrato v1 del ecosistema FunshiEngine.
std::filesystem::path resolverFunshiHome();

// Devuelve la ruta del ejecutable en curso (vacio si no pudo resolverse).
std::filesystem::path rutaEjecutableActual();

// Escribe de forma atomica (<destino>.tmp -> rename) `<funshiHome>/registry/assets.json`.
bool registrarAssetsEnEcosistema(const std::filesystem::path& ejecutable,
                                 const std::string& version,
                                 const std::filesystem::path& funshiHome,
                                 std::string& error);

}  // namespace funshi::assets

namespace funshi::recursos {
using namespace funshi::assets;
}  // namespace funshi::recursos

#endif  // FUNSHI_ASSETS_REGISTRO_ASSETS_H
