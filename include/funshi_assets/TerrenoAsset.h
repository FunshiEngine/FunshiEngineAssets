/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
// Generacion procedural de terrenos (fBm, Ridged Multifractal, Domain Warping),
// erosion termica e hidraulica por gotas, auto-splatmap RGBA, formato binario
// portable .ftern comprimido con miniz e import/export RAW16 y vistas PNG.
#ifndef FUNSHI_ASSETS_TERRENO_ASSET_H
#define FUNSHI_ASSETS_TERRENO_ASSET_H

#include <nlohmann/json.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace funshi::assets {

constexpr int kResolucionTerrenoMin = 33;
constexpr int kResolucionTerrenoMax = 4097;
constexpr int kCanalesSplatMax = 1024;

// Datos completos de un terreno estilo Unity en memoria.
// - heightmap: resolucion x resolucion en 16 bits (0..65535).
// - splatmap: resolucionSplat x resolucionSplat x canalesSplat pesos de 8 bits
//   normalizados (suman 255 en cada texel), un canal por capa de pintura. El
//   generador produce 4 (pasto, roca, arena/cauce, nieve); un editor puede
//   agregar mas capas de a grupos de 4.
// - holemap: (resolucion - 1) x (resolucion - 1) en R8 (255 = solido, 0 = hueco).
// - mapaFlujo: resolucion x resolucion en R8 (caudal acumulado de erosion).
// - mapaVegetacion: resolucion x resolucion en R8 (densidad sugerida de follaje).
struct DatosTerrenoAsset {
    int resolucion = 257;
    float tamanoMundo[3] = {256.0f, 60.0f, 256.0f};
    int resolucionSplat = 256;
    int tamanoChunk = 64;
    // Canales del splatmap por texel: multiplo de 4 entre 4 y kCanalesSplatMax.
    int canalesSplat = 4;

    std::vector<std::uint16_t> heightmap;
    std::vector<std::uint8_t> splatmap;
    std::vector<std::uint8_t> holemap;
    std::vector<std::uint8_t> mapaFlujo;
    std::vector<std::uint8_t> mapaVegetacion;

    float alturaNormalizada(int x, int z) const;
    float alturaMundo(int x, int z) const;
    float alturaMundoBilineal(float u, float v) const;
    std::array<float, 3> normalEn(int x, int z) const;
    float pendienteEn(int x, int z) const;  // 0 = plano, 1 = vertical
    int chunksPorLado() const;
};

struct ParametrosGeneracionTerreno {
    int resolucion = 257;          // Cualquier 2^n + 1 entre 33 y 4097
    float tamanoMundo[3] = {256.0f, 60.0f, 256.0f};
    int resolucionSplat = 0;       // 0 = usar resolucion - 1
    int tamanoChunk = 64;          // Tamano de chunk para colision/LOD
    std::string preset = "montanas";
    unsigned int semilla = 1337u;

    // Ruido base (Musgrave 1989 + Quilez Domain Warping)
    int octavas = 6;
    float frecuencia = 2.5f;
    float lacunaridad = 2.05f;
    float persistencia = 0.5f;
    float mezclaRidged = 0.45f;    // 0 = fBm suave, 1 = crestas afiladas
    float fuerzaWarp = 0.35f;      // deformacion de dominio
    int terrazas = 0;              // 0 = sin terrazas
    bool mascaraIsla = false;      // caida radial en bordes hacia nivel 0

    // Erosion termica (Musgrave 1989)
    int iteracionesTermicas = 10;
    float anguloTalud = 0.55f;     // pendiente umbral en unidades normalizadas

    // Erosion hidraulica por gotas (Beyer 2015)
    int gotasHidraulicas = 25000;
    float inerciaGota = 0.05f;
    float capacidadSedimento = 4.0f;
    float velocidadErosion = 0.30f;
    float velocidadDeposito = 0.30f;
    float evaporacion = 0.02f;
    int radioErosion = 3;
    int pasosMaxGota = 48;

    // Reglas de auto-splatmap (alturas normalizadas 0..1 y pendiente 0..1)
    float cotaArena = 0.22f;
    float cotaNieve = 0.76f;
    float umbralPendienteRoca = 0.40f;
};

struct ResumenTerrenoGenerado {
    int resolucion = 0;
    int resolucionSplat = 0;
    int tamanoChunk = 64;
    int chunksPorLado = 0;
    float alturaMinMundo = 0.0f;
    float alturaMaxMundo = 0.0f;
    float pendienteMediaGrados = 0.0f;
    int gotasSimuladas = 0;
    int iteracionesTermicas = 0;
    std::array<float, 4> coberturaCapas = {0.0f, 0.0f, 0.0f, 0.0f};
};

// Valida que resolucion tenga forma 2^n + 1 dentro de [33, 4097].
bool esResolucionTerrenoValida(int resolucion);

// Aplica configuracion de un preset conocido:
// "montanas"/"mountains", "islas"/"island", "desierto"/"desert",
// "meseta"/"canyon", "colinas"/"hills", "volcan"/"volcano", "plano"/"flat".
bool cargarPresetTerreno(const std::string& preset, ParametrosGeneracionTerreno& params);

// Construye ParametrosGeneracionTerreno desde un objeto JSON (aplicando preset si viene).
bool parametrosTerrenoDesdeJson(const nlohmann::json& spec, ParametrosGeneracionTerreno& params,
                                std::string& error);

// Ejecuta la tuberia completa: ruido fractal -> erosion termica -> erosion hidraulica
// -> auto-splatmap RGBA8 + mascara de vegetacion + holemap solido.
bool generarTerreno(const ParametrosGeneracionTerreno& params, DatosTerrenoAsset& salida,
                    ResumenTerrenoGenerado& resumen, std::string& error);

// Re-muestrea un terreno existente a una nueva resolucion valida (2^n + 1) usando
// interpolacion bilineal en alturas/flujo/vegetacion y vecino cercano en holemap.
bool redimensionarTerreno(const DatosTerrenoAsset& origen, int nuevaResolucion,
                          DatosTerrenoAsset& destino, std::string& error);

// Formato binario portable .ftern (cabecera FTRN + bloques comprimidos con
// miniz). Con 4 canales de splatmap se escribe la v1 (legible por versiones
// anteriores); con mas, la v2, que agrega la cantidad de canales a la cabecera.
// La lectura acepta las dos.
bool guardarTerrenoFtern(const std::filesystem::path& destino, const DatosTerrenoAsset& datos,
                         std::string& error);
bool cargarTerrenoFtern(const std::filesystem::path& archivo, DatosTerrenoAsset& datos,
                        std::string& error);

// Importacion y exportacion de heightmaps 16-bit RAW little-endian (compatible con Unity/WorldMachine).
bool exportarHeightmapRaw16(const std::filesystem::path& destino, const DatosTerrenoAsset& datos,
                            std::string& error);
bool importarHeightmapRaw16(const std::filesystem::path& archivo, int resolucion,
                            DatosTerrenoAsset& datos, std::string& error);

// Exportaciones PNG utiles para inspeccion visual o uso directo como texturas.
bool exportarPreviewTerrenoPng(const std::filesystem::path& destino, const DatosTerrenoAsset& datos,
                               std::string& error);
// El PNG del splatmap lleva los 4 primeros canales (RGBA).
bool exportarSplatmapPng(const std::filesystem::path& destino, const DatosTerrenoAsset& datos,
                         std::string& error);
bool exportarHeightmapPng8(const std::filesystem::path& destino, const DatosTerrenoAsset& datos,
                           std::string& error);

// Lee un .ftern y devuelve un resumen JSON completo (resolucion, tamanoMundo,
// chunks, rango de alturas, huecos y cobertura de capas).
nlohmann::json describirTerreno(const std::filesystem::path& archivoFtern, std::string& error);

}  // namespace funshi::assets

namespace funshi::recursos {
using namespace funshi::assets;
}  // namespace funshi::recursos

#endif  // FUNSHI_ASSETS_TERRENO_ASSET_H
