/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
// CLI standalone para generar e inspeccionar assets mediante solicitudes JSON.
#include "funshi_assets/FunshiAssets.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace {

namespace fs = std::filesystem;
namespace assets = funshi::assets;

// La version sale de project(... VERSION) en CMakeLists.txt.
#ifndef FUNSHI_ASSETS_VERSION
#error "FUNSHI_ASSETS_VERSION debe definirse desde CMake"
#endif
constexpr const char* kVersion = FUNSHI_ASSETS_VERSION;
constexpr int kLadoMaximo = 2048;
constexpr double kDuracionMaxima = 30.0;

nlohmann::json respuestaOk(const nlohmann::json& result) {
    return {{"ok", true}, {"result", result}};
}

nlohmann::json respuestaError(const std::string& code, const std::string& message) {
    return {{"ok", false}, {"error", {{"code", code}, {"message", message}}}};
}

bool validarSobreescritura(const fs::path& ruta, const nlohmann::json& args, std::string& error) {
    std::error_code ec;
    if (fs::exists(ruta, ec) && !args.value("overwrite", false)) {
        error = "Ya existe " + ruta.string() + " (usa overwrite=true para reemplazarlo)";
        return false;
    }
    return true;
}

bool obtenerRutaSalida(const nlohmann::json& args, fs::path& salida, std::string& error) {
    if (!args.contains("output") || !args["output"].is_string() ||
        args["output"].get<std::string>().empty()) {
        if (args.contains("path") && args["path"].is_string() &&
            !args["path"].get<std::string>().empty()) {
            salida = fs::path(args["path"].get<std::string>());
            return true;
        }
        error = "Se requiere el campo de texto 'output' (o 'path')";
        return false;
    }
    salida = fs::path(args["output"].get<std::string>());
    return true;
}

int ejecutarSolicitud(const nlohmann::json& solicitud) {
    if (!solicitud.is_object() || !solicitud.contains("command") || !solicitud["command"].is_string()) {
        std::cout << respuestaError("invalid_request", "La solicitud debe tener 'command' (string)").dump(2)
                  << "\n";
        return 2;
    }
    const std::string cmd = solicitud["command"].get<std::string>();
    const nlohmann::json args = solicitud.contains("args") && solicitud["args"].is_object()
                                    ? solicitud["args"]
                                    : nlohmann::json::object();

    if (cmd == "version") {
        std::cout << respuestaOk({{"name", "FunshiEngineAssets"}, {"version", kVersion}}).dump(2) << "\n";
        return 0;
    }

    if (cmd == "help") {
        std::cout << respuestaOk({
                         {"commands",
                          {"image.create", "image.info", "sprite.slice", "tileset.validate",
                           "pixel.render", "pixel.quantize", "pixel.palette", "pixel.tileset",
                           "texture.create", "material.create", "skybox.create", "mesh.create",
                           "sound.create", "sound.info", "music.create",
                           "terrain.generate", "terrain.info", "terrain.resize",
                           "version", "help"}},
                     })
                         .dump(2)
                  << "\n";
        return 0;
    }

    std::string error;

    // Comandos que no requieren necesariamente el campo 'output'.
    if (cmd == "pixel.palette") {
        if (args.value("listPresets", false)) {
            std::cout << respuestaOk({{"presets", assets::nombresPresetsPaleta()}}).dump(2) << "\n";
            return 0;
        }
        if (args.contains("preset") && args["preset"].is_string() && !args["preset"].get<std::string>().empty()) {
            std::vector<std::string> hexes;
            const std::string nombre = args["preset"].get<std::string>();
            if (!assets::paletaPreset(nombre, hexes)) {
                std::cout << respuestaError("invalid_request", "Preset de paleta desconocido: " + nombre).dump(2)
                          << "\n";
                return 2;
            }
            std::cout << respuestaOk({{"preset", nombre}, {"count", hexes.size()}, {"colors", hexes}}).dump(2)
                      << "\n";
            return 0;
        }
        const std::string inputStr = args.value("input", args.value("path", std::string()));
        if (inputStr.empty()) {
            std::cout << respuestaError("invalid_request",
                                        "Se requiere 'input' (imagen), 'preset' o 'listPresets=true'")
                             .dump(2)
                      << "\n";
            return 2;
        }
        const int maxColors = args.value("maxColors", 16);
        const auto res = assets::extraerPaleta(fs::path(inputStr), maxColors, error);
        if (res.is_null()) {
            std::cout << respuestaError("read_failed", error).dump(2) << "\n";
            return 1;
        }
        std::cout << respuestaOk(res).dump(2) << "\n";
        return 0;
    }

    if (cmd == "pixel.tileset") {
        const std::string inputStr = args.value("input", args.value("baseImage", std::string()));
        if (inputStr.empty()) {
            std::cout << respuestaError("invalid_request", "Se requiere 'input' (tile base PNG)").dump(2) << "\n";
            return 2;
        }
        assets::OpcionesAutotile16 opts;
        opts.prefijo = args.value("prefix", std::string("tile"));
        opts.nombreTileset = args.value("name", opts.prefijo);
        opts.esquinasRedondeadas = args.value("roundedCorners", true);
        if (args.contains("outputDir") && args["outputDir"].is_string()) {
            opts.directorioIndividuales = fs::path(args["outputDir"].get<std::string>());
        }
        if (args.contains("spritesheet") && args["spritesheet"].is_string()) {
            opts.rutaSpritesheet = fs::path(args["spritesheet"].get<std::string>());
        } else if (args.contains("output") && args["output"].is_string()) {
            opts.rutaSpritesheet = fs::path(args["output"].get<std::string>());
        }
        if (args.contains("tilesetJson") && args["tilesetJson"].is_string()) {
            opts.rutaTilesetJson = fs::path(args["tilesetJson"].get<std::string>());
        }
        if (!opts.rutaSpritesheet.empty() && !validarSobreescritura(opts.rutaSpritesheet, args, error)) {
            std::cout << respuestaError("already_exists", error).dump(2) << "\n";
            return 2;
        }
        const auto res = assets::generarAutotiles16(fs::path(inputStr), opts, error);
        if (res.is_null()) {
            std::cout << respuestaError("create_failed", error).dump(2) << "\n";
            return 1;
        }
        std::cout << respuestaOk(res).dump(2) << "\n";
        return 0;
    }

    fs::path ruta;
    if (!obtenerRutaSalida(args, ruta, error)) {
        std::cout << respuestaError("invalid_request", error).dump(2) << "\n";
        return 2;
    }

    if (cmd == "pixel.render") {
        if (!validarSobreescritura(ruta, args, error)) {
            std::cout << respuestaError("already_exists", error).dump(2) << "\n";
            return 2;
        }
        const auto res = assets::renderizarCanvasPixelArt(ruta, args, error);
        if (res.is_null()) {
            std::cout << respuestaError("create_failed", error).dump(2) << "\n";
            return 1;
        }
        std::cout << respuestaOk(res).dump(2) << "\n";
        return 0;
    }

    if (cmd == "pixel.quantize") {
        const std::string inputStr = args.value("input", std::string());
        if (inputStr.empty()) {
            std::cout << respuestaError("invalid_request", "Se requiere 'input' (imagen origen)").dump(2) << "\n";
            return 2;
        }
        if (!validarSobreescritura(ruta, args, error)) {
            std::cout << respuestaError("already_exists", error).dump(2) << "\n";
            return 2;
        }
        assets::OpcionesCuantizacionPixelArt opts;
        opts.scaleFactor = args.value("scaleFactor", 0);
        opts.targetWidth = args.value("targetWidth", args.value("width", 0));
        opts.targetHeight = args.value("targetHeight", args.value("height", 0));
        opts.maxColors = args.value("maxColors", 16);
        opts.toleranciaFondo = args.value("bgTolerance", 24);
        opts.incluirPixelData = args.value("includePixelData", false);
        opts.incluirGrillaAscii = args.value("includeGrid", false);

        const std::string method = args.value("method", std::string("cell_mode"));
        if (method == "nearest") {
            opts.modo = assets::ModoCuantizacion::Nearest;
        } else if (method == "box" || method == "box_then_quantize") {
            opts.modo = assets::ModoCuantizacion::BoxThenQuantize;
        } else {
            opts.modo = assets::ModoCuantizacion::CellMode;
        }

        const std::string dist = args.value("distance", std::string("redmean"));
        opts.metrica = (dist == "rgb") ? assets::MetricaColor::Rgb : assets::MetricaColor::Redmean;

        const std::string dither = args.value("dither", std::string("none"));
        opts.dither = (dither == "bayer4") ? assets::ModoDither::Bayer4 : assets::ModoDither::Ninguno;

        const std::string rmBg = args.value("removeBackground", std::string("none"));
        if (rmBg == "border_flood") {
            opts.limpiezaFondo = assets::LimpiezaFondo::BorderFlood;
        } else if (rmBg == "chroma_key") {
            opts.limpiezaFondo = assets::LimpiezaFondo::ChromaKey;
            if (args.contains("chromaKey") && args["chromaKey"].is_string()) {
                assets::parsearColorHex(args["chromaKey"].get<std::string>(), opts.chromaKey);
            }
        }

        if (args.contains("palette") && args["palette"].is_array()) {
            for (const auto& c : args["palette"]) {
                assets::ColorRgb8 rgb;
                if (c.is_string() && assets::parsearColorHex(c.get<std::string>(), rgb)) {
                    opts.paleta.push_back(rgb);
                }
            }
        } else if (args.contains("palettePreset") && args["palettePreset"].is_string()) {
            std::vector<std::string> hexes;
            if (!assets::paletaPreset(args["palettePreset"].get<std::string>(), hexes)) {
                std::cout << respuestaError("invalid_request", "Preset de paleta desconocido").dump(2) << "\n";
                return 2;
            }
            for (const auto& hx : hexes) {
                assets::ColorRgb8 rgb;
                if (assets::parsearColorHex(hx, rgb)) opts.paleta.push_back(rgb);
            }
        }

        const auto res = assets::cuantizarPixelArt(fs::path(inputStr), ruta, opts, error);
        if (res.is_null()) {
            std::cout << respuestaError("create_failed", error).dump(2) << "\n";
            return 1;
        }
        std::cout << respuestaOk(res).dump(2) << "\n";
        return 0;
    }

    if (cmd == "image.info") {
        const auto info = assets::describirImagen(ruta, error);
        if (info.is_null()) {
            std::cout << respuestaError("read_failed", error).dump(2) << "\n";
            return 1;
        }
        std::cout << respuestaOk({{"output", ruta.string()}, {"image", info}}).dump(2) << "\n";
        return 0;
    }

    if (cmd == "sprite.slice") {
        const fs::path origen = args.contains("input") && args["input"].is_string()
                                    ? fs::path(args["input"].get<std::string>())
                                    : ruta;
        assets::OpcionesCorteSpritesheet opts;
        opts.cols = args.value("cols", 0);
        opts.rows = args.value("rows", 0);
        opts.cellWidth = args.value("cellWidth", 0);
        opts.cellHeight = args.value("cellHeight", 0);
        opts.margin = args.value("margin", 0);
        opts.spacing = args.value("spacing", 0);
        opts.omitirVacios = args.value("skipEmpty", false);
        opts.escribirPngs = args.value("writeFiles", false);
        opts.prefijo = args.value("prefix", std::string("frame"));
        const fs::path dirSalida = args.contains("outputDir") && args["outputDir"].is_string()
                                       ? fs::path(args["outputDir"].get<std::string>())
                                       : (args.contains("output") && args["output"].is_string()
                                              ? fs::path(args["output"].get<std::string>())
                                              : fs::path());
        const auto res = assets::cortarSpritesheet(origen, opts, dirSalida, error);
        if (res.is_null()) {
            std::cout << respuestaError("slice_failed", error).dump(2) << "\n";
            return 1;
        }
        std::cout << respuestaOk(res).dump(2) << "\n";
        return 0;
    }

    if (cmd == "tileset.validate") {
        const auto res = assets::validarTilesetJson(ruta, error);
        if (res.is_null()) {
            std::cout << respuestaError("read_failed", error).dump(2) << "\n";
            return 1;
        }
        std::cout << respuestaOk(res).dump(2) << "\n";
        return 0;
    }

    if (cmd == "sound.info") {
        const auto info = assets::describirSonido(ruta, error);
        if (info.is_null()) {
            std::cout << respuestaError("read_failed", error).dump(2) << "\n";
            return 1;
        }
        std::cout << respuestaOk({{"output", ruta.string()}, {"audio", info}}).dump(2) << "\n";
        return 0;
    }

    if (cmd == "image.create") {
        if (!validarSobreescritura(ruta, args, error)) {
            std::cout << respuestaError("already_exists", error).dump(2) << "\n";
            return 2;
        }
        const int ancho = std::clamp(args.value("width", 32), 1, kLadoMaximo);
        const int alto = std::clamp(args.value("height", ancho), 1, kLadoMaximo);
        assets::FormaImagen forma = assets::FormaImagen::Rectangulo;
        if (!assets::formaDesdeTexto(args.value("shape", std::string()), forma)) {
            std::cout << respuestaError("invalid_request",
                                        "shape debe ser rect, circle, triangle, frame, pacman o ring")
                             .dump(2)
                      << "\n";
            return 2;
        }
        assets::ColorRgba color;
        assets::ColorRgba fondo{0.0f, 0.0f, 0.0f, 0.0f};
        if (args.contains("color") && !assets::colorDesdeJson(args["color"], color)) {
            std::cout << respuestaError("invalid_request", "color invalido").dump(2) << "\n";
            return 2;
        }
        if (args.contains("background") && !assets::colorDesdeJson(args["background"], fondo)) {
            std::cout << respuestaError("invalid_request", "background invalido").dump(2) << "\n";
            return 2;
        }
        assets::OpcionesFormaImagen opts;
        opts.bordePx = std::max(0, args.value("borderPx", 0));
        opts.anguloBoca = args.value("mouthAngle", 55.0f);
        if (!assets::crearImagen(ruta, ancho, alto, forma, color, fondo, error, opts)) {
            std::cout << respuestaError("create_failed", error).dump(2) << "\n";
            return 1;
        }
        const auto desc = assets::describirImagen(ruta, error);
        std::cout << respuestaOk({{"output", ruta.string()}, {"created", true}, {"image", desc}}).dump(2)
                  << "\n";
        return 0;
    }

    if (cmd == "texture.create") {
        if (!validarSobreescritura(ruta, args, error)) {
            std::cout << respuestaError("already_exists", error).dump(2) << "\n";
            return 2;
        }
        const int ancho = std::clamp(args.value("width", 256), 1, kLadoMaximo);
        const int alto = std::clamp(args.value("height", ancho), 1, kLadoMaximo);
        assets::PatronTextura patron = assets::PatronTextura::Arenisca;
        if (!assets::patronDesdeTexto(args.value("pattern", std::string("sandstone")), patron)) {
            std::cout << respuestaError("invalid_request", "pattern invalido").dump(2) << "\n";
            return 2;
        }
        assets::ColorRgba colorBase{0.76f, 0.67f, 0.52f, 1.0f};
        if (args.contains("color") && !assets::colorDesdeJson(args["color"], colorBase)) {
            std::cout << respuestaError("invalid_request", "color invalido").dump(2) << "\n";
            return 2;
        }
        assets::ColorRgba acento{colorBase.r * 0.65f, colorBase.g * 0.65f, colorBase.b * 0.65f, 1.0f};
        if (args.contains("accentColor") && !assets::colorDesdeJson(args["accentColor"], acento)) {
            std::cout << respuestaError("invalid_request", "accentColor invalido").dump(2) << "\n";
            return 2;
        }
        const unsigned int seed = args.value("seed", 1337u);
        if (!assets::crearTexturaProcedural(ruta, ancho, alto, patron, colorBase, acento, error, seed)) {
            std::cout << respuestaError("create_failed", error).dump(2) << "\n";
            return 1;
        }
        std::cout << respuestaOk({{"output", ruta.string()},
                                  {"pattern", assets::nombrePatron(patron)},
                                  {"width", ancho},
                                  {"height", alto},
                                  {"created", true}})
                         .dump(2)
                  << "\n";
        return 0;
    }

    if (cmd == "material.create") {
        const fs::path diffCheck(ruta.string() + "_diffuse.png");
        if (!validarSobreescritura(diffCheck, args, error)) {
            std::cout << respuestaError("already_exists", error).dump(2) << "\n";
            return 2;
        }
        const int ancho = std::clamp(args.value("width", 256), 16, kLadoMaximo);
        const int alto = std::clamp(args.value("height", ancho), 16, kLadoMaximo);
        const float fuerzaNormal = std::clamp(args.value("normalStrength", 3.0f), 0.2f, 12.0f);
        assets::PatronTextura patron = assets::PatronTextura::Arenisca;
        if (!assets::patronDesdeTexto(args.value("pattern", std::string("sandstone")), patron)) {
            std::cout << respuestaError("invalid_request", "pattern invalido").dump(2) << "\n";
            return 2;
        }
        assets::ColorRgba colorBase{0.76f, 0.67f, 0.52f, 1.0f};
        if (args.contains("color") && !assets::colorDesdeJson(args["color"], colorBase)) {
            std::cout << respuestaError("invalid_request", "color invalido").dump(2) << "\n";
            return 2;
        }
        assets::ColorRgba acento{colorBase.r * 0.62f, colorBase.g * 0.60f, colorBase.b * 0.56f, 1.0f};
        if (args.contains("accentColor") && !assets::colorDesdeJson(args["accentColor"], acento)) {
            std::cout << respuestaError("invalid_request", "accentColor invalido").dump(2) << "\n";
            return 2;
        }
        assets::PaqueteMaterialPbr paquete;
        const unsigned int seed = args.value("seed", 1337u);
        if (!assets::crearPaqueteMaterialPbr(ruta, ancho, alto, patron, colorBase, acento,
                                             fuerzaNormal, paquete, error, seed)) {
            std::cout << respuestaError("create_failed", error).dump(2) << "\n";
            return 1;
        }
        std::cout << respuestaOk({{"prefix", ruta.string()},
                                  {"pattern", assets::nombrePatron(patron)},
                                  {"diffuseMap", paquete.diffuse.string()},
                                  {"normalMap", paquete.normal.string()},
                                  {"specularMap", paquete.specular.string()},
                                  {"created", true}})
                         .dump(2)
                  << "\n";
        return 0;
    }

    if (cmd == "skybox.create") {
        const fs::path pxCheck(ruta.string() + "_px.png");
        if (!validarSobreescritura(pxCheck, args, error)) {
            std::cout << respuestaError("already_exists", error).dump(2) << "\n";
            return 2;
        }
        const int lado = std::clamp(args.value("size", 256), 16, kLadoMaximo);
        const std::string preset = args.value("preset", std::string("desert"));
        std::array<fs::path, 6> caras;
        if (!assets::crearSkyboxCubemap(ruta, lado, preset, caras, error)) {
            std::cout << respuestaError("create_failed", error).dump(2) << "\n";
            return 1;
        }
        std::cout << respuestaOk({{"prefix", ruta.string()},
                                  {"preset", preset},
                                  {"size", lado},
                                  {"faces",
                                   {{"px", caras[0].string()},
                                    {"nx", caras[1].string()},
                                    {"py", caras[2].string()},
                                    {"ny", caras[3].string()},
                                    {"pz", caras[4].string()},
                                    {"nz", caras[5].string()}}},
                                  {"created", true}})
                         .dump(2)
                  << "\n";
        return 0;
    }

    if (cmd == "mesh.create") {
        if (!validarSobreescritura(ruta, args, error)) {
            std::cout << respuestaError("already_exists", error).dump(2) << "\n";
            return 2;
        }
        assets::ResumenMallaGenerada resumen;
        if (!assets::crearMallaObj(ruta, args, resumen, error)) {
            std::cout << respuestaError("create_failed", error).dump(2) << "\n";
            return 1;
        }
        std::cout << respuestaOk({{"output", ruta.string()},
                                  {"vertices", resumen.vertices},
                                  {"triangles", resumen.triangulos},
                                  {"parts", resumen.partes},
                                  {"created", true}})
                         .dump(2)
                  << "\n";
        return 0;
    }

    if (cmd == "sound.create") {
        if (!validarSobreescritura(ruta, args, error)) {
            std::cout << respuestaError("already_exists", error).dump(2) << "\n";
            return 2;
        }
        assets::ParametrosSonido p;
        if (!assets::ondaDesdeTexto(args.value("wave", std::string()), p.onda)) {
            std::cout << respuestaError("invalid_request",
                                        "wave debe ser sine, square, triangle, saw o noise")
                             .dump(2)
                      << "\n";
            return 2;
        }
        p.frecuencia = std::clamp(args.value("frequency", 440.0), 20.0, 20000.0);
        p.frecuenciaFinal = std::clamp(args.value("frequencyEnd", 0.0), 0.0, 20000.0);
        p.duracion = std::clamp(args.value("duration", 0.2), 0.01, kDuracionMaxima);
        p.volumen = std::clamp(args.value("volume", 0.6), 0.0, 1.0);
        p.muestrasPorSegundo = std::clamp(args.value("sampleRate", 22050), 8000, 96000);
        if (!assets::crearSonido(ruta, p, error)) {
            std::cout << respuestaError("create_failed", error).dump(2) << "\n";
            return 1;
        }
        const auto desc = assets::describirSonido(ruta, error);
        std::cout << respuestaOk({{"output", ruta.string()}, {"created", true}, {"audio", desc}}).dump(2)
                  << "\n";
        return 0;
    }

    if (cmd == "music.create") {
        if (!validarSobreescritura(ruta, args, error)) {
            std::cout << respuestaError("already_exists", error).dump(2) << "\n";
            return 2;
        }
        assets::ResumenMusicaGenerada resumen;
        if (!assets::crearMusicaWav(ruta, args, resumen, error)) {
            std::cout << respuestaError("create_failed", error).dump(2) << "\n";
            return 1;
        }
        std::cout << respuestaOk({{"output", ruta.string()},
                                  {"durationSeconds", resumen.duracionSegundos},
                                  {"sampleRate", resumen.sampleRate},
                                  {"tracks", resumen.pistas},
                                  {"notes", resumen.notas},
                                  {"created", true}})
                         .dump(2)
                  << "\n";
        return 0;
    }

    if (cmd == "terrain.info") {
        const auto info = assets::describirTerreno(ruta, error);
        if (info.is_null()) {
            std::cout << respuestaError("read_failed", error).dump(2) << "\n";
            return 1;
        }
        std::cout << respuestaOk({{"output", ruta.string()}, {"terrain", info}}).dump(2) << "\n";
        return 0;
    }

    if (cmd == "terrain.generate") {
        if (!validarSobreescritura(ruta, args, error)) {
            std::cout << respuestaError("already_exists", error).dump(2) << "\n";
            return 2;
        }
        assets::ParametrosGeneracionTerreno params;
        if (!assets::parametrosTerrenoDesdeJson(args, params, error)) {
            std::cout << respuestaError("invalid_request", error).dump(2) << "\n";
            return 2;
        }
        assets::DatosTerrenoAsset datos;
        assets::ResumenTerrenoGenerado resumen;
        if (!assets::generarTerreno(params, datos, resumen, error)) {
            std::cout << respuestaError("create_failed", error).dump(2) << "\n";
            return 1;
        }
        if (!assets::guardarTerrenoFtern(ruta, datos, error)) {
            std::cout << respuestaError("create_failed", error).dump(2) << "\n";
            return 1;
        }
        nlohmann::json extra = nlohmann::json::object();
        if (args.contains("previewPng") && args["previewPng"].is_string() &&
            !args["previewPng"].get<std::string>().empty()) {
            const fs::path p = args["previewPng"].get<std::string>();
            if (!assets::exportarPreviewTerrenoPng(p, datos, error)) {
                std::cout << respuestaError("create_failed", error).dump(2) << "\n";
                return 1;
            }
            extra["previewPng"] = p.string();
        }
        if (args.contains("splatmapPng") && args["splatmapPng"].is_string() &&
            !args["splatmapPng"].get<std::string>().empty()) {
            const fs::path p = args["splatmapPng"].get<std::string>();
            if (!assets::exportarSplatmapPng(p, datos, error)) {
                std::cout << respuestaError("create_failed", error).dump(2) << "\n";
                return 1;
            }
            extra["splatmapPng"] = p.string();
        }
        if (args.contains("heightmapPng") && args["heightmapPng"].is_string() &&
            !args["heightmapPng"].get<std::string>().empty()) {
            const fs::path p = args["heightmapPng"].get<std::string>();
            if (!assets::exportarHeightmapPng8(p, datos, error)) {
                std::cout << respuestaError("create_failed", error).dump(2) << "\n";
                return 1;
            }
            extra["heightmapPng"] = p.string();
        }
        if (args.contains("raw16") && args["raw16"].is_string() &&
            !args["raw16"].get<std::string>().empty()) {
            const fs::path p = args["raw16"].get<std::string>();
            if (!assets::exportarHeightmapRaw16(p, datos, error)) {
                std::cout << respuestaError("create_failed", error).dump(2) << "\n";
                return 1;
            }
            extra["raw16"] = p.string();
        }
        nlohmann::json res = {
            {"output", ruta.string()},
            {"preset", params.preset},
            {"resolution", resumen.resolucion},
            {"splatResolution", resumen.resolucionSplat},
            {"chunkSize", resumen.tamanoChunk},
            {"chunksPerSide", resumen.chunksPorLado},
            {"worldSize", {datos.tamanoMundo[0], datos.tamanoMundo[1], datos.tamanoMundo[2]}},
            {"minHeightWorld", resumen.alturaMinMundo},
            {"maxHeightWorld", resumen.alturaMaxMundo},
            {"meanSlopeDegrees", resumen.pendienteMediaGrados},
            {"dropletsSimulated", resumen.gotasSimuladas},
            {"thermalIterations", resumen.iteracionesTermicas},
            {"layerCoveragePercent",
             {{"grass", resumen.coberturaCapas[0]},
              {"rock", resumen.coberturaCapas[1]},
              {"sand", resumen.coberturaCapas[2]},
              {"snow", resumen.coberturaCapas[3]}}},
            {"created", true},
        };
        if (!extra.empty()) res["exports"] = extra;
        std::cout << respuestaOk(res).dump(2) << "\n";
        return 0;
    }

    if (cmd == "terrain.resize") {
        if (!args.contains("input") || !args["input"].is_string() ||
            !args.contains("resolution") || !args["resolution"].is_number_integer()) {
            std::cout << respuestaError("invalid_request",
                                        "terrain.resize requiere 'input', 'output' y 'resolution'")
                             .dump(2)
                      << "\n";
            return 2;
        }
        if (!validarSobreescritura(ruta, args, error)) {
            std::cout << respuestaError("already_exists", error).dump(2) << "\n";
            return 2;
        }
        assets::DatosTerrenoAsset origen;
        if (!assets::cargarTerrenoFtern(fs::path(args["input"].get<std::string>()), origen, error)) {
            std::cout << respuestaError("read_failed", error).dump(2) << "\n";
            return 1;
        }
        assets::DatosTerrenoAsset destino;
        const int nuevaRes = args["resolution"].get<int>();
        if (!assets::redimensionarTerreno(origen, nuevaRes, destino, error) ||
            !assets::guardarTerrenoFtern(ruta, destino, error)) {
            std::cout << respuestaError("create_failed", error).dump(2) << "\n";
            return 1;
        }
        std::cout << respuestaOk({{"output", ruta.string()},
                                  {"previousResolution", origen.resolucion},
                                  {"resolution", destino.resolucion},
                                  {"chunksPerSide", destino.chunksPorLado()},
                                  {"created", true}})
                         .dump(2)
                  << "\n";
        return 0;
    }

    std::cout << respuestaError("unknown_command", "Comando desconocido: " + cmd).dump(2) << "\n";
    return 2;
}

void imprimirAyuda() {
    std::cout << "FunshiAssets " << kVersion << " - Generador standalone de assets para FunshiEngine\n"
              << "Uso:\n"
              << "  FunshiAssets help | --help\n"
              << "  FunshiAssets version | --version\n"
              << "  FunshiAssets --register\n"
              << "  FunshiAssets --serve-jsonl\n"
              << "  FunshiAssets --request < solicitud.json\n"
              << "  FunshiAssets --request-file solicitud.json\n";
}

int ejecutarServeJsonl() {
#ifdef _WIN32
    // JSONL usa \n como fin de linea. En modo texto, Windows convierte cada \n
    // de stdout en \r\n; en binario sale tal cual. stdin tambien pasa a
    // binario: las lineas con \r\n se siguen aceptando porque abajo se quita
    // el \r final.
    std::fflush(stdout);
    _setmode(_fileno(stdout), _O_BINARY);
    _setmode(_fileno(stdin), _O_BINARY);
#endif
    // Registro best-effort en <FUNSHI_HOME>/registry/assets.json salvo desactivacion explicita.
    const char* noReg = std::getenv("FUNSHI_ASSETS_NO_REGISTER");
    if (!noReg || std::string(noReg) != "1") {
        std::string errReg;
        assets::registrarAssetsEnEcosistema(assets::rutaEjecutableActual(), kVersion,
                                            assets::resolverFunshiHome(), errReg);
    }

    std::string linea;
    while (std::getline(std::cin, linea)) {
        if (!linea.empty() && linea.back() == '\r') linea.pop_back();
        const std::size_t primero = linea.find_first_not_of(" \t");
        if (primero == std::string::npos) continue;

        const auto solicitud = nlohmann::json::parse(linea, nullptr, false);
        if (solicitud.is_discarded() || !solicitud.is_object()) {
            std::cout << respuestaError("invalid_json", "No se pudo parsear el JSON de entrada").dump() << "\n"
                      << std::flush;
            continue;
        }

        // Capturar la salida de ejecutarSolicitud para emitir exactamente 1 linea JSON con 'id'.
        std::ostringstream captura;
        auto* prevBuf = std::cout.rdbuf(captura.rdbuf());
        ejecutarSolicitud(solicitud);
        std::cout.rdbuf(prevBuf);

        auto resp = nlohmann::json::parse(captura.str(), nullptr, false);
        if (resp.is_discarded() || !resp.is_object()) {
            resp = respuestaError("internal_error", "Respuesta interna no valida");
        }
        if (solicitud.contains("id")) {
            resp["id"] = solicitud["id"];
        }
        std::cout << resp.dump() << "\n" << std::flush;
    }
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        imprimirAyuda();
        return 0;
    }
    const std::string arg1 = argv[1];
    if (arg1 == "help" || arg1 == "--help" || arg1 == "-h") {
        imprimirAyuda();
        return 0;
    }
    if (arg1 == "version" || arg1 == "--version") {
        std::cout << "FunshiAssets " << kVersion << "\n";
        return 0;
    }
    if (arg1 == "--register") {
        std::string errReg;
        const fs::path home = assets::resolverFunshiHome();
        const fs::path exe = assets::rutaEjecutableActual();
        if (!assets::registrarAssetsEnEcosistema(exe, kVersion, home, errReg)) {
            std::cout << respuestaError("register_failed", errReg).dump(2) << "\n";
            return 1;
        }
        std::cout << respuestaOk({{"registered", true},
                                  {"registryFile", (home / "registry" / "assets.json").string()},
                                  {"executable", exe.string()},
                                  {"version", kVersion}})
                         .dump(2)
                  << "\n";
        return 0;
    }
    if (arg1 == "--serve-jsonl") {
        return ejecutarServeJsonl();
    }

    std::string contenido;
    if (arg1 == "--request") {
        std::ostringstream ss;
        ss << std::cin.rdbuf();
        contenido = ss.str();
    } else if (arg1 == "--request-file") {
        if (argc < 3) {
            std::cout << respuestaError("invalid_request", "Falta la ruta despues de --request-file").dump(2)
                      << "\n";
            return 2;
        }
        std::ifstream f(argv[2], std::ios::binary);
        if (!f.is_open()) {
            std::cout << respuestaError("file_not_found", std::string("No se pudo abrir ") + argv[2]).dump(2)
                      << "\n";
            return 1;
        }
        std::ostringstream ss;
        ss << f.rdbuf();
        contenido = ss.str();
    } else {
        std::cout << respuestaError("invalid_args", "Argumento no reconocido: " + arg1).dump(2) << "\n";
        return 2;
    }

    const auto solicitud = nlohmann::json::parse(contenido, nullptr, false);
    if (solicitud.is_discarded()) {
        std::cout << respuestaError("invalid_json", "No se pudo parsear el JSON de entrada").dump(2) << "\n";
        return 2;
    }
    return ejecutarSolicitud(solicitud);
}
