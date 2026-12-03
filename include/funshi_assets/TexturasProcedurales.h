/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
// Generadores procedurales de texturas PBR (diffuse, normal, specular) y skybox cubemap.
#ifndef FUNSHI_ASSETS_TEXTURAS_PROCEDURALES_H
#define FUNSHI_ASSETS_TEXTURAS_PROCEDURALES_H

#include "funshi_assets/ImagenesAsset.h"

#include <array>
#include <filesystem>
#include <string>

namespace funshi::assets {

enum class PatronTextura {
    Arenisca,
    Ladrillo,
    CajaMadera,
    Concreto,
    Metal,
    SitioBombaA,
    SitioBombaB,
    Rejilla,
    Camuflaje,
};

struct PaqueteMaterialPbr {
    std::filesystem::path diffuse;
    std::filesystem::path normal;
    std::filesystem::path specular;
};

// Reconoce nombres en espanol o ingles ("sandstone"/"arenisca", "brick"/"ladrillo",
// "wood_crate"/"caja_madera", "concrete"/"concreto", "metal", "bombsite_a"/"sitio_a",
// "bombsite_b"/"sitio_b", "grid"/"rejilla", "camo"/"camuflaje").
bool patronDesdeTexto(const std::string& texto, PatronTextura& patron);
const char* nombrePatron(PatronTextura patron);

// Genera una textura difusa procedural RGBA8 en PNG.
bool crearTexturaProcedural(const std::filesystem::path& destino, int ancho, int alto,
                            PatronTextura patron, const ColorRgba& colorBase,
                            const ColorRgba& colorAcento, std::string& error,
                            unsigned int semilla = 1337u);

// Genera paquete completo PBR: <base>_diffuse.png, <base>_normal.png y <base>_specular.png.
bool crearPaqueteMaterialPbr(const std::filesystem::path& rutaBaseSinExt, int ancho, int alto,
                             PatronTextura patron, const ColorRgba& colorBase,
                             const ColorRgba& colorAcento, float fuerzaNormal,
                             PaqueteMaterialPbr& salida, std::string& error,
                             unsigned int semilla = 1337u);

// Genera 6 caras PNG sin costuras (+X, -X, +Y, -Y, +Z, -Z) para el componente Skybox.
// preset: "desert"/"desierto", "dusk"/"atardecer", "day"/"dia", "night"/"noche".
bool crearSkyboxCubemap(const std::filesystem::path& prefijoSinExt, int lado,
                        const std::string& preset,
                        std::array<std::filesystem::path, 6>& carasSalida,
                        std::string& error);

}  // namespace funshi::assets

namespace funshi::recursos {
using namespace funshi::assets;
}  // namespace funshi::recursos

#endif  // FUNSHI_ASSETS_TEXTURAS_PROCEDURALES_H
