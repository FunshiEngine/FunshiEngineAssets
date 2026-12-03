/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
#include "funshi_assets/TerrenoAsset.h"

#include "funshi_assets/ImagenesAsset.h"
#include "terreno/ErosionTerreno.h"
#include "terreno/RuidoTerreno.h"

#include <miniz/miniz.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

namespace funshi::assets {

namespace fs = std::filesystem;

namespace {

constexpr char kMagicFtern[4] = {'F', 'T', 'R', 'N'};
constexpr std::uint32_t kVersionFtern = 1u;
constexpr std::uint32_t kVersionFternCanales = 2u;  // agrega canalesSplat
constexpr float kRadAGrados = 57.29577951308232f;

std::string minusculas(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

inline std::uint8_t floatAU8(float v) {
    return static_cast<std::uint8_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f);
}

inline std::uint16_t floatAU16(float v) {
    return static_cast<std::uint16_t>(std::clamp(v, 0.0f, 1.0f) * 65535.0f + 0.5f);
}

float smoothstep(float e0, float e1, float x) {
    if (e1 <= e0) return x >= e1 ? 1.0f : 0.0f;
    const float t = std::clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

bool asegurarDirectorioPadre(const fs::path& destino, std::string& error) {
    const fs::path padre = destino.parent_path();
    if (padre.empty()) return true;
    std::error_code ec;
    fs::create_directories(padre, ec);
    if (ec) {
        error = "No se pudo crear el directorio " + padre.string() + ": " + ec.message();
        return false;
    }
    return true;
}

template <typename T>
void escribirValor(std::vector<std::uint8_t>& buf, const T& val) {
    const auto* p = reinterpret_cast<const std::uint8_t*>(&val);
    buf.insert(buf.end(), p, p + sizeof(T));
}

template <typename T>
bool leerValor(const std::vector<std::uint8_t>& buf, std::size_t& offset, T& val) {
    if (offset + sizeof(T) > buf.size()) return false;
    std::memcpy(&val, buf.data() + offset, sizeof(T));
    offset += sizeof(T);
    return true;
}

bool validarDatosTerreno(const DatosTerrenoAsset& datos, std::string& error) {
    if (!esResolucionTerrenoValida(datos.resolucion)) {
        error = "Resolucion invalida: debe ser 2^n + 1 entre 33 y 4097";
        return false;
    }
    if (datos.resolucionSplat < 16 || datos.resolucionSplat > 4096) {
        error = "resolucionSplat fuera de rango (16..4096)";
        return false;
    }
    const std::size_t nAlt = static_cast<std::size_t>(datos.resolucion) * static_cast<std::size_t>(datos.resolucion);
    if (datos.canalesSplat < 4 || datos.canalesSplat > kCanalesSplatMax ||
        datos.canalesSplat % 4 != 0) {
        error = "canalesSplat fuera de rango (multiplo de 4 entre 4 y " +
                std::to_string(kCanalesSplatMax) + ")";
        return false;
    }
    const std::size_t nSplat = static_cast<std::size_t>(datos.resolucionSplat) *
                               static_cast<std::size_t>(datos.resolucionSplat) *
                               static_cast<std::size_t>(datos.canalesSplat);
    const std::size_t nHoles = static_cast<std::size_t>(datos.resolucion - 1) *
                               static_cast<std::size_t>(datos.resolucion - 1);
    if (datos.heightmap.size() != nAlt) {
        error = "El buffer heightmap no coincide con resolucion x resolucion";
        return false;
    }
    if (datos.splatmap.size() != nSplat) {
        error = "El buffer splatmap no coincide con resolucionSplat x resolucionSplat x canalesSplat";
        return false;
    }
    if (datos.holemap.size() != nHoles) {
        error = "El buffer holemap no coincide con (resolucion - 1)^2";
        return false;
    }
    if (datos.mapaFlujo.size() != nAlt || datos.mapaVegetacion.size() != nAlt) {
        error = "Los mapas de flujo/vegetacion no coinciden con resolucion x resolucion";
        return false;
    }
    return true;
}

void calcularAutoSplatYVegetacion(const ParametrosGeneracionTerreno& params,
                                  const std::vector<float>& flujoFloat,
                                  DatosTerrenoAsset& datos,
                                  std::array<float, 4>& coberturaSalida) {
    const int res = datos.resolucion;
    const int resSplat = datos.resolucionSplat;
    datos.splatmap.assign(static_cast<std::size_t>(resSplat) * static_cast<std::size_t>(resSplat) * 4u, 0u);
    datos.mapaFlujo.assign(static_cast<std::size_t>(res) * static_cast<std::size_t>(res), 0u);
    datos.mapaVegetacion.assign(static_cast<std::size_t>(res) * static_cast<std::size_t>(res), 0u);

    float maxFlujo = 0.0f;
    for (float f : flujoFloat) maxFlujo = std::max(maxFlujo, f);
    const float invMaxFlujo = maxFlujo > 1e-5f ? (1.0f / std::log1p(maxFlujo)) : 0.0f;

    for (int z = 0; z < res; ++z) {
        for (int x = 0; x < res; ++x) {
            const std::size_t idx = static_cast<std::size_t>(z) * static_cast<std::size_t>(res) +
                                    static_cast<std::size_t>(x);
            const float flNorm = invMaxFlujo > 0.0f
                                     ? std::clamp(std::log1p(flujoFloat[idx]) * invMaxFlujo, 0.0f, 1.0f)
                                     : 0.0f;
            datos.mapaFlujo[idx] = floatAU8(flNorm);

            const float h = datos.alturaNormalizada(x, z);
            const float pend = datos.pendienteEn(x, z);
            // Vegetacion preferente en zonas medias, poco empinadas y fuera de nieve/arena pura.
            const float factorAltura = smoothstep(params.cotaArena, params.cotaArena + 0.14f, h) *
                                       (1.0f - smoothstep(params.cotaNieve - 0.14f, params.cotaNieve, h));
            const float factorPend = 1.0f - smoothstep(params.umbralPendienteRoca * 0.55f,
                                                       params.umbralPendienteRoca, pend);
            const float factorHumedad = std::clamp(0.65f + flNorm * 0.55f, 0.0f, 1.0f);
            datos.mapaVegetacion[idx] = floatAU8(factorAltura * factorPend * factorHumedad);
        }
    }

    double sumaCapas[4] = {0.0, 0.0, 0.0, 0.0};
    const bool esDesierto = (minusculas(params.preset) == "desierto" || minusculas(params.preset) == "desert");

    for (int sz = 0; sz < resSplat; ++sz) {
        const float v = resSplat > 1 ? static_cast<float>(sz) / static_cast<float>(resSplat - 1) : 0.0f;
        const int hz = std::clamp(static_cast<int>(v * static_cast<float>(res - 1) + 0.5f), 0, res - 1);
        for (int sx = 0; sx < resSplat; ++sx) {
            const float u = resSplat > 1 ? static_cast<float>(sx) / static_cast<float>(resSplat - 1) : 0.0f;
            const int hx = std::clamp(static_cast<int>(u * static_cast<float>(res - 1) + 0.5f), 0, res - 1);

            const std::size_t hIdx = static_cast<std::size_t>(hz) * static_cast<std::size_t>(res) +
                                     static_cast<std::size_t>(hx);
            const float h = datos.alturaNormalizada(hx, hz);
            const float pend = datos.pendienteEn(hx, hz);
            const float fl = static_cast<float>(datos.mapaFlujo[hIdx]) / 255.0f;

            // R = pasto/suelo, G = roca/acantilado, B = arena/cauce, A = nieve/cumbre.
            float wRoca = smoothstep(params.umbralPendienteRoca * 0.65f, params.umbralPendienteRoca * 1.15f, pend);
            float wNieve = smoothstep(params.cotaNieve - 0.08f, params.cotaNieve + 0.08f, h) * (1.0f - wRoca * 0.75f);
            float wArena = (1.0f - smoothstep(params.cotaArena - 0.07f, params.cotaArena + 0.09f, h)) +
                           fl * 0.55f * (1.0f - wRoca);
            if (esDesierto) {
                wArena = std::max(wArena, 0.85f * (1.0f - wRoca));
                wNieve = 0.0f;
            }
            wArena = std::clamp(wArena, 0.0f, 1.0f);
            float wPasto = std::max(0.05f, 1.0f - std::clamp(wRoca + wNieve + wArena, 0.0f, 1.0f));
            if (esDesierto) wPasto *= 0.15f;

            const float total = wPasto + wRoca + wArena + wNieve;
            const float inv = total > 1e-6f ? (1.0f / total) : 0.25f;
            wPasto *= inv;
            wRoca *= inv;
            wArena *= inv;
            wNieve *= inv;

            // Cuantiza garantizando que R + G + B + A == 255 exacto.
            int r = static_cast<int>(wPasto * 255.0f + 0.5f);
            int g = static_cast<int>(wRoca * 255.0f + 0.5f);
            int b = static_cast<int>(wArena * 255.0f + 0.5f);
            int a = 255 - (r + g + b);
            if (a < 0) {
                r = std::max(0, r + a);
                a = std::max(0, 255 - (r + g + b));
            } else if (a > 255) {
                a = 255;
            }

            const std::size_t sIdx = (static_cast<std::size_t>(sz) * static_cast<std::size_t>(resSplat) +
                                      static_cast<std::size_t>(sx)) * 4u;
            datos.splatmap[sIdx + 0] = static_cast<std::uint8_t>(r);
            datos.splatmap[sIdx + 1] = static_cast<std::uint8_t>(g);
            datos.splatmap[sIdx + 2] = static_cast<std::uint8_t>(b);
            datos.splatmap[sIdx + 3] = static_cast<std::uint8_t>(a);

            sumaCapas[0] += wPasto;
            sumaCapas[1] += wRoca;
            sumaCapas[2] += wArena;
            sumaCapas[3] += wNieve;
        }
    }

    const double totalPix = static_cast<double>(resSplat) * static_cast<double>(resSplat);
    for (int i = 0; i < 4; ++i) {
        coberturaSalida[static_cast<std::size_t>(i)] =
            totalPix > 0.0 ? static_cast<float>((sumaCapas[i] / totalPix) * 100.0) : 0.0f;
    }
}

}  // namespace

// --- Metodos de consulta de DatosTerrenoAsset ----------------------------

float DatosTerrenoAsset::alturaNormalizada(int x, int z) const {
    if (resolucion <= 0 || heightmap.empty()) return 0.0f;
    const int cx = std::clamp(x, 0, resolucion - 1);
    const int cz = std::clamp(z, 0, resolucion - 1);
    const std::size_t idx = static_cast<std::size_t>(cz) * static_cast<std::size_t>(resolucion) +
                            static_cast<std::size_t>(cx);
    if (idx >= heightmap.size()) return 0.0f;
    return static_cast<float>(heightmap[idx]) / 65535.0f;
}

float DatosTerrenoAsset::alturaMundo(int x, int z) const {
    return alturaNormalizada(x, z) * tamanoMundo[1];
}

float DatosTerrenoAsset::alturaMundoBilineal(float u, float v) const {
    if (resolucion < 2 || heightmap.empty()) return 0.0f;
    const float fx = std::clamp(u, 0.0f, 1.0f) * static_cast<float>(resolucion - 1);
    const float fz = std::clamp(v, 0.0f, 1.0f) * static_cast<float>(resolucion - 1);
    const int x0 = std::clamp(static_cast<int>(fx), 0, resolucion - 2);
    const int z0 = std::clamp(static_cast<int>(fz), 0, resolucion - 2);
    const float tx = fx - static_cast<float>(x0);
    const float tz = fz - static_cast<float>(z0);

    const float h00 = alturaMundo(x0, z0);
    const float h10 = alturaMundo(x0 + 1, z0);
    const float h01 = alturaMundo(x0, z0 + 1);
    const float h11 = alturaMundo(x0 + 1, z0 + 1);

    const float a = h00 * (1.0f - tx) + h10 * tx;
    const float b = h01 * (1.0f - tx) + h11 * tx;
    return a * (1.0f - tz) + b * tz;
}

std::array<float, 3> DatosTerrenoAsset::normalEn(int x, int z) const {
    if (resolucion < 2 || heightmap.empty()) return {0.0f, 1.0f, 0.0f};
    const float pasoX = tamanoMundo[0] / static_cast<float>(resolucion - 1);
    const float pasoZ = tamanoMundo[2] / static_cast<float>(resolucion - 1);
    const int xL = std::max(0, x - 1);
    const int xR = std::min(resolucion - 1, x + 1);
    const int zD = std::max(0, z - 1);
    const int zU = std::min(resolucion - 1, z + 1);

    const float dhdx = (alturaMundo(xR, z) - alturaMundo(xL, z)) /
                       std::max(1e-4f, static_cast<float>(xR - xL) * pasoX);
    const float dhdz = (alturaMundo(x, zU) - alturaMundo(x, zD)) /
                       std::max(1e-4f, static_cast<float>(zU - zD) * pasoZ);

    float nx = -dhdx;
    float ny = 1.0f;
    float nz = -dhdz;
    const float len = std::sqrt(nx * nx + ny * ny + nz * nz);
    if (len > 1e-6f) {
        nx /= len;
        ny /= len;
        nz /= len;
    }
    return {nx, ny, nz};
}

float DatosTerrenoAsset::pendienteEn(int x, int z) const {
    const auto n = normalEn(x, z);
    return std::clamp(1.0f - n[1], 0.0f, 1.0f);
}

int DatosTerrenoAsset::chunksPorLado() const {
    if (resolucion < 2 || tamanoChunk <= 0) return 0;
    const int celdas = resolucion - 1;
    return (celdas + tamanoChunk - 1) / tamanoChunk;
}

// --- API publica ---------------------------------------------------------

bool esResolucionTerrenoValida(int resolucion) {
    if (resolucion < kResolucionTerrenoMin || resolucion > kResolucionTerrenoMax) return false;
    const int celdas = resolucion - 1;
    return celdas > 0 && ((celdas & (celdas - 1)) == 0);
}

bool cargarPresetTerreno(const std::string& preset, ParametrosGeneracionTerreno& params) {
    const std::string p = minusculas(preset);
    if (p.empty() || p == "montanas" || p == "mountains" || p == "mountain") {
        params.preset = "montanas";
        params.octavas = 6;
        params.frecuencia = 2.6f;
        params.mezclaRidged = 0.55f;
        params.fuerzaWarp = 0.35f;
        params.terrazas = 0;
        params.mascaraIsla = false;
        params.iteracionesTermicas = 10;
        params.gotasHidraulicas = 25000;
        params.cotaArena = 0.20f;
        params.cotaNieve = 0.74f;
        params.umbralPendienteRoca = 0.38f;
        return true;
    }
    if (p == "islas" || p == "island" || p == "isla") {
        params.preset = "islas";
        params.octavas = 6;
        params.frecuencia = 2.4f;
        params.mezclaRidged = 0.35f;
        params.fuerzaWarp = 0.40f;
        params.terrazas = 0;
        params.mascaraIsla = true;
        params.iteracionesTermicas = 8;
        params.gotasHidraulicas = 20000;
        params.cotaArena = 0.24f;
        params.cotaNieve = 0.84f;
        params.umbralPendienteRoca = 0.42f;
        return true;
    }
    if (p == "desierto" || p == "desert") {
        params.preset = "desierto";
        params.octavas = 5;
        params.frecuencia = 2.2f;
        params.mezclaRidged = 0.15f;
        params.fuerzaWarp = 0.50f;
        params.terrazas = 0;
        params.mascaraIsla = false;
        params.iteracionesTermicas = 6;
        params.gotasHidraulicas = 6000;
        params.cotaArena = 0.85f;
        params.cotaNieve = 1.0f;
        params.umbralPendienteRoca = 0.48f;
        return true;
    }
    if (p == "meseta" || p == "canyon" || p == "canon") {
        params.preset = "meseta";
        params.octavas = 5;
        params.frecuencia = 2.1f;
        params.mezclaRidged = 0.40f;
        params.fuerzaWarp = 0.45f;
        params.terrazas = 6;
        params.mascaraIsla = false;
        params.iteracionesTermicas = 6;
        params.gotasHidraulicas = 15000;
        params.cotaArena = 0.28f;
        params.cotaNieve = 0.92f;
        params.umbralPendienteRoca = 0.32f;
        return true;
    }
    if (p == "colinas" || p == "hills") {
        params.preset = "colinas";
        params.octavas = 5;
        params.frecuencia = 2.0f;
        params.mezclaRidged = 0.10f;
        params.fuerzaWarp = 0.20f;
        params.terrazas = 0;
        params.mascaraIsla = false;
        params.iteracionesTermicas = 6;
        params.gotasHidraulicas = 12000;
        params.cotaArena = 0.15f;
        params.cotaNieve = 0.95f;
        params.umbralPendienteRoca = 0.50f;
        return true;
    }
    if (p == "volcan" || p == "volcano") {
        params.preset = "volcan";
        params.octavas = 6;
        params.frecuencia = 3.0f;
        params.mezclaRidged = 0.50f;
        params.fuerzaWarp = 0.25f;
        params.terrazas = 0;
        params.mascaraIsla = true;
        params.iteracionesTermicas = 12;
        params.gotasHidraulicas = 22000;
        params.cotaArena = 0.18f;
        params.cotaNieve = 0.88f;
        params.umbralPendienteRoca = 0.30f;
        return true;
    }
    if (p == "plano" || p == "flat") {
        params.preset = "plano";
        params.iteracionesTermicas = 0;
        params.gotasHidraulicas = 0;
        params.terrazas = 0;
        params.mascaraIsla = false;
        return true;
    }
    return false;
}

bool parametrosTerrenoDesdeJson(const nlohmann::json& spec, ParametrosGeneracionTerreno& params,
                                std::string& error) {
    if (!spec.is_object()) {
        error = "La especificacion de terreno debe ser un objeto JSON";
        return false;
    }
    if (spec.contains("preset")) {
        if (!spec["preset"].is_string() || !cargarPresetTerreno(spec["preset"].get<std::string>(), params)) {
            error = "Preset de terreno no soportado (usa montanas, islas, desierto, meseta, colinas, volcan o plano)";
            return false;
        }
    }
    if (spec.contains("resolution")) params.resolucion = spec["resolution"].get<int>();
    if (spec.contains("splatResolution")) params.resolucionSplat = spec["splatResolution"].get<int>();
    if (spec.contains("chunkSize")) params.tamanoChunk = spec["chunkSize"].get<int>();
    if (spec.contains("seed")) params.semilla = spec["seed"].get<unsigned int>();

    if (spec.contains("worldSize") && spec["worldSize"].is_array() && spec["worldSize"].size() >= 3) {
        params.tamanoMundo[0] = static_cast<float>(spec["worldSize"][0].get<double>());
        params.tamanoMundo[1] = static_cast<float>(spec["worldSize"][1].get<double>());
        params.tamanoMundo[2] = static_cast<float>(spec["worldSize"][2].get<double>());
    }
    if (spec.contains("octaves")) params.octavas = spec["octaves"].get<int>();
    if (spec.contains("frequency")) params.frecuencia = static_cast<float>(spec["frequency"].get<double>());
    if (spec.contains("lacunarity")) params.lacunaridad = static_cast<float>(spec["lacunarity"].get<double>());
    if (spec.contains("persistence")) params.persistencia = static_cast<float>(spec["persistence"].get<double>());
    if (spec.contains("ridgedMix")) params.mezclaRidged = static_cast<float>(spec["ridgedMix"].get<double>());
    if (spec.contains("warpStrength")) params.fuerzaWarp = static_cast<float>(spec["warpStrength"].get<double>());
    if (spec.contains("terraces")) params.terrazas = spec["terraces"].get<int>();
    if (spec.contains("islandMask")) params.mascaraIsla = spec["islandMask"].get<bool>();
    if (spec.contains("thermalIterations")) params.iteracionesTermicas = spec["thermalIterations"].get<int>();
    if (spec.contains("talusAngle")) params.anguloTalud = static_cast<float>(spec["talusAngle"].get<double>());
    if (spec.contains("droplets")) params.gotasHidraulicas = spec["droplets"].get<int>();
    if (spec.contains("erosionRadius")) params.radioErosion = spec["erosionRadius"].get<int>();
    if (spec.contains("sandHeight")) params.cotaArena = static_cast<float>(spec["sandHeight"].get<double>());
    if (spec.contains("snowHeight")) params.cotaNieve = static_cast<float>(spec["snowHeight"].get<double>());
    if (spec.contains("rockSlope")) params.umbralPendienteRoca = static_cast<float>(spec["rockSlope"].get<double>());

    if (!esResolucionTerrenoValida(params.resolucion)) {
        error = "resolution debe ser 2^n + 1 entre 33 y 4097 (ej. 65, 129, 257, 513, 1025, 2049, 4097)";
        return false;
    }
    if (params.tamanoMundo[0] <= 0.0f || params.tamanoMundo[1] <= 0.0f || params.tamanoMundo[2] <= 0.0f) {
        error = "worldSize debe tener 3 valores positivos [anchoX, alturaMaxY, largoZ]";
        return false;
    }
    return true;
}

bool generarTerreno(const ParametrosGeneracionTerreno& params, DatosTerrenoAsset& salida,
                    ResumenTerrenoGenerado& resumen, std::string& error) {
    if (!esResolucionTerrenoValida(params.resolucion)) {
        error = "Resolucion de terreno invalida: debe ser 2^n + 1 entre 33 y 4097";
        return false;
    }
    if (params.tamanoMundo[0] <= 0.0f || params.tamanoMundo[1] <= 0.0f || params.tamanoMundo[2] <= 0.0f) {
        error = "tamanoMundo debe tener componentes positivos";
        return false;
    }

    salida = DatosTerrenoAsset{};
    salida.resolucion = params.resolucion;
    salida.tamanoMundo[0] = params.tamanoMundo[0];
    salida.tamanoMundo[1] = params.tamanoMundo[1];
    salida.tamanoMundo[2] = params.tamanoMundo[2];
    salida.resolucionSplat = params.resolucionSplat > 0
                                 ? std::clamp(params.resolucionSplat, 16, 4096)
                                 : (params.resolucion - 1);
    salida.tamanoChunk = std::clamp(params.tamanoChunk, 16, std::max(16, params.resolucion - 1));

    // 1. Alturas base (fBm + Ridged Multifractal + Domain Warping)
    std::vector<float> alturas;
    terreno_detalle::generarAlturasBase(params, alturas);

    // 2. Erosion termica (Musgrave 1989)
    terreno_detalle::aplicarErosionTermica(params.resolucion, std::max(0, params.iteracionesTermicas),
                                           params.anguloTalud, alturas);

    // 3. Erosion hidraulica por gotas (Beyer 2015)
    std::vector<float> flujo;
    terreno_detalle::aplicarErosionHidraulica(params, alturas, flujo);

    // 4. Cuantizacion a 16 bits + holemap solido inicial
    salida.heightmap.resize(alturas.size());
    float minH = 1.0f;
    float maxH = 0.0f;
    for (std::size_t i = 0; i < alturas.size(); ++i) {
        const float h = std::clamp(alturas[i], 0.0f, 1.0f);
        salida.heightmap[i] = floatAU16(h);
        minH = std::min(minH, h);
        maxH = std::max(maxH, h);
    }
    const std::size_t nCeldas = static_cast<std::size_t>(params.resolucion - 1) *
                                static_cast<std::size_t>(params.resolucion - 1);
    salida.holemap.assign(nCeldas, 255u);

    // 5. Auto-splatmap RGBA8 + mascara de vegetacion + estadisticas
    resumen = ResumenTerrenoGenerado{};
    calcularAutoSplatYVegetacion(params, flujo, salida, resumen.coberturaCapas);

    double sumaAngulo = 0.0;
    for (int z = 0; z < salida.resolucion; ++z) {
        for (int x = 0; x < salida.resolucion; ++x) {
            const auto n = salida.normalEn(x, z);
            sumaAngulo += static_cast<double>(std::acos(std::clamp(n[1], -1.0f, 1.0f)) * kRadAGrados);
        }
    }

    resumen.resolucion = salida.resolucion;
    resumen.resolucionSplat = salida.resolucionSplat;
    resumen.tamanoChunk = salida.tamanoChunk;
    resumen.chunksPorLado = salida.chunksPorLado();
    resumen.alturaMinMundo = minH * salida.tamanoMundo[1];
    resumen.alturaMaxMundo = maxH * salida.tamanoMundo[1];
    resumen.pendienteMediaGrados =
        static_cast<float>(sumaAngulo / static_cast<double>(salida.heightmap.size()));
    resumen.gotasSimuladas = std::max(0, params.gotasHidraulicas);
    resumen.iteracionesTermicas = std::max(0, params.iteracionesTermicas);
    return true;
}

bool redimensionarTerreno(const DatosTerrenoAsset& origen, int nuevaResolucion,
                          DatosTerrenoAsset& destino, std::string& error) {
    if (!validarDatosTerreno(origen, error)) return false;
    if (!esResolucionTerrenoValida(nuevaResolucion)) {
        error = "nuevaResolucion debe ser 2^n + 1 entre 33 y 4097";
        return false;
    }
    if (nuevaResolucion == origen.resolucion) {
        destino = origen;
        return true;
    }

    destino = DatosTerrenoAsset{};
    destino.resolucion = nuevaResolucion;
    destino.tamanoMundo[0] = origen.tamanoMundo[0];
    destino.tamanoMundo[1] = origen.tamanoMundo[1];
    destino.tamanoMundo[2] = origen.tamanoMundo[2];
    destino.resolucionSplat = origen.resolucionSplat;
    destino.tamanoChunk = std::clamp(origen.tamanoChunk, 16, std::max(16, nuevaResolucion - 1));
    destino.canalesSplat = origen.canalesSplat;
    destino.splatmap = origen.splatmap;

    const std::size_t nAlt = static_cast<std::size_t>(nuevaResolucion) * static_cast<std::size_t>(nuevaResolucion);
    destino.heightmap.resize(nAlt);
    destino.mapaFlujo.resize(nAlt);
    destino.mapaVegetacion.resize(nAlt);

    auto muestrearU8 = [&](const std::vector<std::uint8_t>& src, float u, float v) -> std::uint8_t {
        const float fx = std::clamp(u, 0.0f, 1.0f) * static_cast<float>(origen.resolucion - 1);
        const float fz = std::clamp(v, 0.0f, 1.0f) * static_cast<float>(origen.resolucion - 1);
        const int x0 = std::clamp(static_cast<int>(fx), 0, origen.resolucion - 2);
        const int z0 = std::clamp(static_cast<int>(fz), 0, origen.resolucion - 2);
        const float tx = fx - static_cast<float>(x0);
        const float tz = fz - static_cast<float>(z0);
        const auto get = [&](int x, int z) -> float {
            return static_cast<float>(src[static_cast<std::size_t>(z) * static_cast<std::size_t>(origen.resolucion) +
                                          static_cast<std::size_t>(x)]) / 255.0f;
        };
        const float a = get(x0, z0) * (1.0f - tx) + get(x0 + 1, z0) * tx;
        const float b = get(x0, z0 + 1) * (1.0f - tx) + get(x0 + 1, z0 + 1) * tx;
        return floatAU8(a * (1.0f - tz) + b * tz);
    };

    const float invY = origen.tamanoMundo[1] > 1e-5f ? (1.0f / origen.tamanoMundo[1]) : 0.0f;
    for (int z = 0; z < nuevaResolucion; ++z) {
        const float v = static_cast<float>(z) / static_cast<float>(nuevaResolucion - 1);
        for (int x = 0; x < nuevaResolucion; ++x) {
            const float u = static_cast<float>(x) / static_cast<float>(nuevaResolucion - 1);
            const std::size_t idx = static_cast<std::size_t>(z) * static_cast<std::size_t>(nuevaResolucion) +
                                    static_cast<std::size_t>(x);
            destino.heightmap[idx] = floatAU16(origen.alturaMundoBilineal(u, v) * invY);
            destino.mapaFlujo[idx] = muestrearU8(origen.mapaFlujo, u, v);
            destino.mapaVegetacion[idx] = muestrearU8(origen.mapaVegetacion, u, v);
        }
    }

    const int celdasNuevo = nuevaResolucion - 1;
    const int celdasOrig = origen.resolucion - 1;
    destino.holemap.resize(static_cast<std::size_t>(celdasNuevo) * static_cast<std::size_t>(celdasNuevo));
    for (int z = 0; z < celdasNuevo; ++z) {
        const int oz = std::clamp(z * celdasOrig / celdasNuevo, 0, celdasOrig - 1);
        for (int x = 0; x < celdasNuevo; ++x) {
            const int ox = std::clamp(x * celdasOrig / celdasNuevo, 0, celdasOrig - 1);
            destino.holemap[static_cast<std::size_t>(z) * static_cast<std::size_t>(celdasNuevo) +
                            static_cast<std::size_t>(x)] =
                origen.holemap[static_cast<std::size_t>(oz) * static_cast<std::size_t>(celdasOrig) +
                               static_cast<std::size_t>(ox)];
        }
    }
    return true;
}

bool guardarTerrenoFtern(const fs::path& destino, const DatosTerrenoAsset& datos, std::string& error) {
    if (!validarDatosTerreno(datos, error)) return false;
    if (!asegurarDirectorioPadre(destino, error)) return false;

    // Empaqueta payload crudo en memoria y lo comprime con miniz.
    std::vector<std::uint8_t> crudo;
    const std::size_t bytesH = datos.heightmap.size() * sizeof(std::uint16_t);
    const std::size_t bytesS = datos.splatmap.size();
    const std::size_t bytesHole = datos.holemap.size();
    const std::size_t bytesFl = datos.mapaFlujo.size();
    const std::size_t bytesVeg = datos.mapaVegetacion.size();
    crudo.reserve(bytesH + bytesS + bytesHole + bytesFl + bytesVeg);

    const auto anexarBytes = [&crudo](const void* ptr, std::size_t n) {
        const auto* b = reinterpret_cast<const std::uint8_t*>(ptr);
        crudo.insert(crudo.end(), b, b + n);
    };
    anexarBytes(datos.heightmap.data(), bytesH);
    anexarBytes(datos.splatmap.data(), bytesS);
    anexarBytes(datos.holemap.data(), bytesHole);
    anexarBytes(datos.mapaFlujo.data(), bytesFl);
    anexarBytes(datos.mapaVegetacion.data(), bytesVeg);

    mz_ulong destLen = mz_compressBound(static_cast<mz_ulong>(crudo.size()));
    std::vector<std::uint8_t> comprimido(static_cast<std::size_t>(destLen));
    const int mzRes = mz_compress(comprimido.data(), &destLen, crudo.data(),
                                  static_cast<mz_ulong>(crudo.size()));
    if (mzRes != MZ_OK) {
        error = "Fallo al comprimir terreno .ftern con miniz";
        return false;
    }
    comprimido.resize(static_cast<std::size_t>(destLen));

    std::vector<std::uint8_t> cabecera;
    cabecera.insert(cabecera.end(), kMagicFtern, kMagicFtern + 4);
    const bool conCanales = datos.canalesSplat != 4;
    escribirValor(cabecera, conCanales ? kVersionFternCanales : kVersionFtern);
    escribirValor(cabecera, static_cast<std::uint32_t>(datos.resolucion));
    escribirValor(cabecera, static_cast<std::uint32_t>(datos.resolucionSplat));
    escribirValor(cabecera, static_cast<std::uint32_t>(datos.tamanoChunk));
    if (conCanales) escribirValor(cabecera, static_cast<std::uint32_t>(datos.canalesSplat));
    escribirValor(cabecera, datos.tamanoMundo[0]);
    escribirValor(cabecera, datos.tamanoMundo[1]);
    escribirValor(cabecera, datos.tamanoMundo[2]);
    escribirValor(cabecera, static_cast<std::uint64_t>(crudo.size()));
    escribirValor(cabecera, static_cast<std::uint64_t>(comprimido.size()));

    std::ofstream out(destino, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        error = "No se pudo abrir para escritura: " + destino.string();
        return false;
    }
    out.write(reinterpret_cast<const char*>(cabecera.data()), static_cast<std::streamsize>(cabecera.size()));
    out.write(reinterpret_cast<const char*>(comprimido.data()), static_cast<std::streamsize>(comprimido.size()));
    if (!out.good()) {
        error = "Error de escritura en " + destino.string();
        return false;
    }
    return true;
}

bool cargarTerrenoFtern(const fs::path& archivo, DatosTerrenoAsset& datos, std::string& error) {
    std::ifstream in(archivo, std::ios::binary);
    if (!in.is_open()) {
        error = "No se pudo abrir " + archivo.string();
        return false;
    }
    std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (bytes.size() < 48) {
        error = "Archivo .ftern demasiado corto o corrupto";
        return false;
    }
    if (std::memcmp(bytes.data(), kMagicFtern, 4) != 0) {
        error = "Firma magica invalida (se esperaba FTRN)";
        return false;
    }

    std::size_t off = 4;
    std::uint32_t version = 0, res = 0, resSplat = 0, chunk = 0, canales = 4;
    float tamX = 0.0f, tamY = 0.0f, tamZ = 0.0f;
    std::uint64_t tamCrudo = 0, tamComp = 0;
    if (!leerValor(bytes, off, version) || !leerValor(bytes, off, res) ||
        !leerValor(bytes, off, resSplat) || !leerValor(bytes, off, chunk)) {
        error = "Cabecera .ftern truncada";
        return false;
    }
    if (version != kVersionFtern && version != kVersionFternCanales) {
        error = "Version .ftern no soportada: " + std::to_string(version);
        return false;
    }
    if ((version == kVersionFternCanales && !leerValor(bytes, off, canales)) ||
        !leerValor(bytes, off, tamX) || !leerValor(bytes, off, tamY) || !leerValor(bytes, off, tamZ) ||
        !leerValor(bytes, off, tamCrudo) || !leerValor(bytes, off, tamComp)) {
        error = "Cabecera .ftern truncada";
        return false;
    }
    if (canales < 4 || canales > static_cast<std::uint32_t>(kCanalesSplatMax) || canales % 4 != 0) {
        error = "Cantidad de canales del splatmap invalida en .ftern";
        return false;
    }
    if (!esResolucionTerrenoValida(static_cast<int>(res))) {
        error = "Resolucion invalida en .ftern";
        return false;
    }
    if (off + tamComp > bytes.size()) {
        error = "Payload comprimido .ftern truncado";
        return false;
    }

    const std::size_t nAlt = static_cast<std::size_t>(res) * static_cast<std::size_t>(res);
    const std::size_t nSplat = static_cast<std::size_t>(resSplat) * static_cast<std::size_t>(resSplat) *
                               static_cast<std::size_t>(canales);
    const std::size_t nHoles = static_cast<std::size_t>(res - 1) * static_cast<std::size_t>(res - 1);
    const std::size_t esperado = nAlt * sizeof(std::uint16_t) + nSplat + nHoles + nAlt + nAlt;
    if (tamCrudo != esperado) {
        error = "Tamano de payload .ftern inconsistente con la cabecera";
        return false;
    }

    std::vector<std::uint8_t> crudo(esperado);
    mz_ulong outLen = static_cast<mz_ulong>(esperado);
    const int mzRes = mz_uncompress(crudo.data(), &outLen, bytes.data() + off,
                                    static_cast<mz_ulong>(tamComp));
    if (mzRes != MZ_OK || outLen != esperado) {
        error = "Fallo al descomprimir payload .ftern con miniz";
        return false;
    }

    datos = DatosTerrenoAsset{};
    datos.resolucion = static_cast<int>(res);
    datos.resolucionSplat = static_cast<int>(resSplat);
    datos.tamanoChunk = static_cast<int>(chunk);
    datos.canalesSplat = static_cast<int>(canales);
    datos.tamanoMundo[0] = tamX;
    datos.tamanoMundo[1] = tamY;
    datos.tamanoMundo[2] = tamZ;

    datos.heightmap.resize(nAlt);
    datos.splatmap.resize(nSplat);
    datos.holemap.resize(nHoles);
    datos.mapaFlujo.resize(nAlt);
    datos.mapaVegetacion.resize(nAlt);

    std::size_t p = 0;
    std::memcpy(datos.heightmap.data(), crudo.data() + p, nAlt * sizeof(std::uint16_t));
    p += nAlt * sizeof(std::uint16_t);
    std::memcpy(datos.splatmap.data(), crudo.data() + p, nSplat);
    p += nSplat;
    std::memcpy(datos.holemap.data(), crudo.data() + p, nHoles);
    p += nHoles;
    std::memcpy(datos.mapaFlujo.data(), crudo.data() + p, nAlt);
    p += nAlt;
    std::memcpy(datos.mapaVegetacion.data(), crudo.data() + p, nAlt);
    return true;
}

bool exportarHeightmapRaw16(const fs::path& destino, const DatosTerrenoAsset& datos, std::string& error) {
    if (!esResolucionTerrenoValida(datos.resolucion) ||
        datos.heightmap.size() != static_cast<std::size_t>(datos.resolucion) * static_cast<std::size_t>(datos.resolucion)) {
        error = "Datos de heightmap invalidos para exportar RAW16";
        return false;
    }
    if (!asegurarDirectorioPadre(destino, error)) return false;
    std::ofstream out(destino, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        error = "No se pudo crear " + destino.string();
        return false;
    }
    out.write(reinterpret_cast<const char*>(datos.heightmap.data()),
              static_cast<std::streamsize>(datos.heightmap.size() * sizeof(std::uint16_t)));
    return out.good();
}

bool importarHeightmapRaw16(const fs::path& archivo, int resolucion,
                            DatosTerrenoAsset& datos, std::string& error) {
    if (!esResolucionTerrenoValida(resolucion)) {
        error = "Resolucion invalida para importar RAW16 (debe ser 2^n + 1 entre 33 y 4097)";
        return false;
    }
    std::ifstream in(archivo, std::ios::binary);
    if (!in.is_open()) {
        error = "No se pudo abrir " + archivo.string();
        return false;
    }
    const std::size_t nAlt = static_cast<std::size_t>(resolucion) * static_cast<std::size_t>(resolucion);
    std::vector<std::uint16_t> buf(nAlt);
    in.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(nAlt * sizeof(std::uint16_t)));
    if (in.gcount() != static_cast<std::streamsize>(nAlt * sizeof(std::uint16_t))) {
        error = "El archivo RAW16 no tiene el tamano esperado para resolucion " + std::to_string(resolucion);
        return false;
    }

    datos.resolucion = resolucion;
    datos.heightmap = std::move(buf);
    if (datos.resolucionSplat < 16) datos.resolucionSplat = resolucion - 1;
    datos.tamanoChunk = std::clamp(datos.tamanoChunk, 16, std::max(16, resolucion - 1));
    datos.holemap.assign(static_cast<std::size_t>(resolucion - 1) * static_cast<std::size_t>(resolucion - 1), 255u);
    ParametrosGeneracionTerreno p;
    p.resolucion = resolucion;
    std::vector<float> flujoCero(nAlt, 0.0f);
    std::array<float, 4> cob;
    calcularAutoSplatYVegetacion(p, flujoCero, datos, cob);
    return true;
}

bool exportarPreviewTerrenoPng(const fs::path& destino, const DatosTerrenoAsset& datos, std::string& error) {
    if (!validarDatosTerreno(datos, error)) return false;

    const int res = datos.resolucion;
    const int resSplat = datos.resolucionSplat;
    std::vector<std::uint8_t> rgba(static_cast<std::size_t>(res) * static_cast<std::size_t>(res) * 4u, 255u);

    // Paleta de vista previa por capa: Pasto, Roca, Arena, Nieve.
    static constexpr float kCol[4][3] = {
        {0.26f, 0.50f, 0.22f},  // R: pasto
        {0.46f, 0.43f, 0.40f},  // G: roca
        {0.78f, 0.70f, 0.48f},  // B: arena / cauce
        {0.93f, 0.95f, 0.98f},  // A: nieve
    };

    // Luz direccional fija para sombreado topografico (hillshading).
    const float lx = 0.55f, ly = 0.72f, lz = 0.42f;
    const float lLen = std::sqrt(lx * lx + ly * ly + lz * lz);
    const float ldx = lx / lLen, ldy = ly / lLen, ldz = lz / lLen;

    for (int z = 0; z < res; ++z) {
        const float v = static_cast<float>(z) / static_cast<float>(res - 1);
        const int sz = std::clamp(static_cast<int>(v * static_cast<float>(resSplat - 1) + 0.5f), 0, resSplat - 1);
        for (int x = 0; x < res; ++x) {
            const float u = static_cast<float>(x) / static_cast<float>(res - 1);
            const int sx = std::clamp(static_cast<int>(u * static_cast<float>(resSplat - 1) + 0.5f), 0, resSplat - 1);

            const std::size_t sIdx = (static_cast<std::size_t>(sz) * static_cast<std::size_t>(resSplat) +
                                      static_cast<std::size_t>(sx)) *
                                     static_cast<std::size_t>(datos.canalesSplat);
            const float w[4] = {
                datos.splatmap[sIdx + 0] / 255.0f,
                datos.splatmap[sIdx + 1] / 255.0f,
                datos.splatmap[sIdx + 2] / 255.0f,
                datos.splatmap[sIdx + 3] / 255.0f,
            };

            float r = 0.0f, g = 0.0f, b = 0.0f;
            for (int c = 0; c < 4; ++c) {
                r += kCol[c][0] * w[c];
                g += kCol[c][1] * w[c];
                b += kCol[c][2] * w[c];
            }
            // Las capas agregadas por el editor no tienen color en el asset:
            // se ven en gris medio.
            for (int c = 4; c < datos.canalesSplat; ++c) {
                const float extra = datos.splatmap[sIdx + static_cast<std::size_t>(c)] / 255.0f * 0.5f;
                r += extra;
                g += extra;
                b += extra;
            }

            const auto n = datos.normalEn(x, z);
            const float ndl = std::max(0.0f, n[0] * ldx + n[1] * ldy + n[2] * ldz);
            const float luz = 0.30f + 0.75f * ndl;

            const std::size_t idx = (static_cast<std::size_t>(z) * static_cast<std::size_t>(res) +
                                     static_cast<std::size_t>(x)) * 4u;
            rgba[idx + 0] = floatAU8(r * luz);
            rgba[idx + 1] = floatAU8(g * luz);
            rgba[idx + 2] = floatAU8(b * luz);
            rgba[idx + 3] = 255u;
        }
    }
    return guardarPngRgba(destino, res, res, rgba.data(), error);
}

bool exportarSplatmapPng(const fs::path& destino, const DatosTerrenoAsset& datos, std::string& error) {
    if (!validarDatosTerreno(datos, error)) return false;
    if (datos.canalesSplat == 4)
        return guardarPngRgba(destino, datos.resolucionSplat, datos.resolucionSplat,
                              datos.splatmap.data(), error);
    const std::size_t texels = static_cast<std::size_t>(datos.resolucionSplat) *
                               static_cast<std::size_t>(datos.resolucionSplat);
    const auto canales = static_cast<std::size_t>(datos.canalesSplat);
    std::vector<std::uint8_t> rgba(texels * 4u);
    for (std::size_t i = 0; i < texels; ++i)
        std::copy_n(datos.splatmap.begin() + static_cast<std::ptrdiff_t>(i * canales), 4,
                    rgba.begin() + static_cast<std::ptrdiff_t>(i * 4u));
    return guardarPngRgba(destino, datos.resolucionSplat, datos.resolucionSplat, rgba.data(),
                          error);
}

bool exportarHeightmapPng8(const fs::path& destino, const DatosTerrenoAsset& datos, std::string& error) {
    if (!validarDatosTerreno(datos, error)) return false;
    const int res = datos.resolucion;
    std::vector<std::uint8_t> rgba(static_cast<std::size_t>(res) * static_cast<std::size_t>(res) * 4u, 255u);
    for (std::size_t i = 0; i < datos.heightmap.size(); ++i) {
        const std::uint8_t g = static_cast<std::uint8_t>(datos.heightmap[i] >> 8);
        rgba[i * 4 + 0] = g;
        rgba[i * 4 + 1] = g;
        rgba[i * 4 + 2] = g;
        rgba[i * 4 + 3] = 255u;
    }
    return guardarPngRgba(destino, res, res, rgba.data(), error);
}

nlohmann::json describirTerreno(const fs::path& archivoFtern, std::string& error) {
    DatosTerrenoAsset datos;
    if (!cargarTerrenoFtern(archivoFtern, datos, error)) return nullptr;

    float minH = 1.0f, maxH = 0.0f;
    for (std::uint16_t h16 : datos.heightmap) {
        const float h = static_cast<float>(h16) / 65535.0f;
        minH = std::min(minH, h);
        maxH = std::max(maxH, h);
    }

    int huecos = 0;
    for (std::uint8_t h : datos.holemap) {
        if (h == 0) ++huecos;
    }

    const auto canales = static_cast<std::size_t>(datos.canalesSplat);
    std::vector<double> suma(canales, 0.0);
    const std::size_t pix = datos.splatmap.size() / canales;
    for (std::size_t i = 0; i < pix; ++i)
        for (std::size_t c = 0; c < canales; ++c) suma[c] += datos.splatmap[i * canales + c] / 255.0;
    const auto cobertura = [&](std::size_t c) {
        return pix > 0 ? (suma[c] / static_cast<double>(pix)) * 100.0 : 0.0;
    };
    // Las 4 primeras con su nombre de siempre; las agregadas por el editor
    // como layerN.
    nlohmann::json coberturas = {
        {"grass", cobertura(0)}, {"rock", cobertura(1)}, {"sand", cobertura(2)}, {"snow", cobertura(3)}};
    for (std::size_t c = 4; c < canales; ++c) coberturas["layer" + std::to_string(c)] = cobertura(c);

    std::error_code ec;
    const auto tamBytes = fs::file_size(archivoFtern, ec);

    return {
        {"format", "ftern"},
        {"version", datos.canalesSplat == 4 ? kVersionFtern : kVersionFternCanales},
        {"splatChannels", datos.canalesSplat},
        {"fileSizeBytes", tamBytes},
        {"resolution", datos.resolucion},
        {"splatResolution", datos.resolucionSplat},
        {"chunkSize", datos.tamanoChunk},
        {"chunksPerSide", datos.chunksPorLado()},
        {"worldSize", {datos.tamanoMundo[0], datos.tamanoMundo[1], datos.tamanoMundo[2]}},
        {"minHeightWorld", minH * datos.tamanoMundo[1]},
        {"maxHeightWorld", maxH * datos.tamanoMundo[1]},
        {"holeCount", huecos},
        {"layerCoveragePercent", coberturas},
    };
}

}  // namespace funshi::assets
