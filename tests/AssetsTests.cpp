/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
#include "funshi_assets/FunshiAssets.h"

#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace {

namespace fs = std::filesystem;
namespace assets = funshi::assets;

int gFallos = 0;

void check(bool condicion, const char* descripcion) {
    if (!condicion) {
        std::cerr << "[FALLO] " << descripcion << "\n";
        ++gFallos;
    }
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
};

void probarImagenes() {
    CarpetaTemporal tmp("funshi_assets_img");
    std::string error;

    assets::FormaImagen forma = assets::FormaImagen::Rectangulo;
    check(assets::formaDesdeTexto("circle", forma) && forma == assets::FormaImagen::Circulo,
          "formaDesdeTexto reconoce 'circle'");
    check(assets::formaDesdeTexto("anillo", forma) && forma == assets::FormaImagen::Anillo,
          "formaDesdeTexto reconoce 'anillo'");
    check(!assets::formaDesdeTexto("estrella", forma),
          "formaDesdeTexto rechaza formas desconocidas");

    assets::ColorRgba rojo;
    check(assets::colorDesdeJson(nlohmann::json("rojo"), rojo) && rojo.r > 0.8f,
          "colorDesdeJson reconoce nombre en espanol");

    const fs::path archivo = tmp.ruta / "circulo.png";
    assets::ColorRgba fondo{0.0f, 0.0f, 0.0f, 0.0f};
    check(assets::crearImagen(archivo, 32, 32, assets::FormaImagen::Circulo, rojo, fondo, error),
          "crearImagen genera un PNG circular valido");
    check(fs::exists(archivo) && fs::file_size(archivo) > 64,
          "el PNG generado existe en disco y no esta vacio");

    const auto desc = assets::describirImagen(archivo, error);
    check(!desc.is_null() && desc.value("width", 0) == 32 && desc.value("height", 0) == 32 &&
              desc.value("hasAlpha", false) && desc["averageColor"].value("name", "") == "rojo",
          "describirImagen lee medidas, alfa y color dominante del PNG");

    // Compatibilidad con el alias funshi::recursos para transicion gradual desde FunshiEngineCLI.
    const fs::path aliasArchivo = tmp.ruta / "marco_compat.png";
    funshi::recursos::OpcionesFormaImagen opts;
    opts.bordePx = 3;
    check(funshi::recursos::crearImagen(aliasArchivo, 24, 24, funshi::recursos::FormaImagen::Marco,
                                        rojo, fondo, error, opts),
          "alias funshi::recursos mantiene compatibilidad de API");

    // Corte de spritesheet (4x2) con exportacion de PNGs y omitirVacios.
    const fs::path sheet = tmp.ruta / "hoja.png";
    std::vector<std::uint8_t> pix(64u * 32u * 4u, 0u);
    // Pintamos solo la celda (1, 0) [x=16..31, y=0..15] y la celda (0, 1) [x=0..15, y=16..31].
    for (int y = 0; y < 16; ++y) {
        for (int x = 16; x < 32; ++x) {
            auto* p = &pix[(static_cast<std::size_t>(y) * 64u + static_cast<std::size_t>(x)) * 4u];
            p[0] = 255; p[3] = 255;
        }
    }
    for (int y = 16; y < 32; ++y) {
        for (int x = 0; x < 16; ++x) {
            auto* p = &pix[(static_cast<std::size_t>(y) * 64u + static_cast<std::size_t>(x)) * 4u];
            p[1] = 255; p[3] = 255;
        }
    }
    check(assets::guardarPngRgba(sheet, 64, 32, pix.data(), error), "crea hoja 64x32 para slice");

    assets::OpcionesCorteSpritesheet sliceOpts;
    sliceOpts.cols = 4;
    sliceOpts.rows = 2;
    sliceOpts.omitirVacios = true;
    sliceOpts.escribirPngs = true;
    sliceOpts.prefijo = "hero";
    const fs::path outDir = tmp.ruta / "cortes";
    const auto sliceRes = assets::cortarSpritesheet(sheet, sliceOpts, outDir, error);
    check(!sliceRes.is_null() && sliceRes.value("totalCells", 0) == 8 &&
              sliceRes.value("frameCount", 0) == 2 &&
              sliceRes["frames"][0].value("index", -1) == 1 &&
              fs::exists(outDir / "hero_1.png") && fs::exists(outDir / "hero_4.png"),
          "cortarSpritesheet calcula uvRect, omite vacios y exporta PNGs");

    // Validacion de tileset JSON (valido y con desajuste).
    const fs::path tilesetOk = tmp.ruta / "mundo.json";
    {
        std::ofstream f(tilesetOk);
        f << nlohmann::json({{"tilewidth", 16},
                             {"tileheight", 16},
                             {"image", "hoja.png"},
                             {"imagewidth", 64},
                             {"imageheight", 32},
                             {"columns", 4},
                             {"tilecount", 8}})
                 .dump(2);
    }
    const auto valOk = assets::validarTilesetJson(tilesetOk, error);
    check(!valOk.is_null() && valOk.value("valid", false) &&
              valOk.value("expectedColumns", 0) == 4 && valOk.value("expectedTileCount", 0) == 8,
          "validarTilesetJson acepta un tileset consistente");

    const fs::path tilesetBad = tmp.ruta / "malo.json";
    {
        std::ofstream f(tilesetBad);
        f << nlohmann::json({{"tilewidth", 16},
                             {"tileheight", 16},
                             {"image", "hoja.png"},
                             {"columns", 9}})
                 .dump(2);
    }
    const auto valBad = assets::validarTilesetJson(tilesetBad, error);
    check(!valBad.is_null() && !valBad.value("valid", true) && !valBad["errors"].empty(),
          "validarTilesetJson detecta columnas inconsistentes");
}

void probarTexturasYSkybox() {
    CarpetaTemporal tmp("funshi_assets_tex");
    std::string error;

    assets::PatronTextura patron = assets::PatronTextura::Arenisca;
    check(assets::patronDesdeTexto("wood_crate", patron) && patron == assets::PatronTextura::CajaMadera,
          "patronDesdeTexto reconoce 'wood_crate'");
    check(!assets::patronDesdeTexto("marmol_inexistente", patron),
          "patronDesdeTexto rechaza patrones desconocidos");

    const fs::path difusa = tmp.ruta / "caja.png";
    assets::ColorRgba base{0.72f, 0.56f, 0.36f, 1.0f};
    assets::ColorRgba acento{0.45f, 0.32f, 0.18f, 1.0f};
    check(assets::crearTexturaProcedural(difusa, 64, 64, patron, base, acento, error, 42u),
          "crearTexturaProcedural genera textura difusa PNG");
    const auto desc = assets::describirImagen(difusa, error);
    check(!desc.is_null() && desc.value("width", 0) == 64 && desc.value("height", 0) == 64,
          "textura procedural se decodifica con las dimensiones esperadas");

    assets::PaqueteMaterialPbr paquete;
    check(assets::crearPaqueteMaterialPbr(tmp.ruta / "pbr_ladrillo", 64, 64,
                                          assets::PatronTextura::Ladrillo, base, acento, 3.0f,
                                          paquete, error, 99u),
          "crearPaqueteMaterialPbr genera diffuse, normal y specular");
    check(fs::exists(paquete.diffuse) && fs::exists(paquete.normal) && fs::exists(paquete.specular),
          "los 3 mapas PBR existen en disco");

    std::array<fs::path, 6> caras;
    check(assets::crearSkyboxCubemap(tmp.ruta / "cielo", 32, "desert", caras, error),
          "crearSkyboxCubemap genera las 6 caras PNG");
    bool todasExisten = true;
    for (const auto& c : caras) {
        if (!fs::exists(c) || fs::file_size(c) == 0) todasExisten = false;
    }
    check(todasExisten, "las 6 caras del skybox existen y no estan vacias");
}

void probarMallas() {
    CarpetaTemporal tmp("funshi_assets_mesh");
    std::string error;

    const fs::path caja = tmp.ruta / "caja.obj";
    assets::ResumenMallaGenerada resumen;
    check(assets::crearMallaObj(caja, {{"primitive", "box"}, {"size", {2.0, 1.0, 3.0}}}, resumen, error),
          "crearMallaObj genera una caja valida");
    check(resumen.vertices > 0 && resumen.triangulos == 12 && resumen.partes == 1 && fs::exists(caja),
          "resumen de caja tiene 12 triangulos y 1 parte");

    const fs::path compuesto = tmp.ruta / "arco_torre.obj";
    const nlohmann::json spec = {
        {"parts",
         {
             {{"primitive", "arch"}, {"size", {4.0, 3.0, 1.0}}, {"position", {0.0, 1.5, 0.0}}},
             {{"primitive", "cylinder"}, {"radius", 0.5}, {"height", 2.0}, {"position", {2.5, 1.0, 0.0}}},
             {{"primitive", "sphere"}, {"radius", 0.6}, {"position", {2.5, 2.6, 0.0}}},
         }},
    };
    assets::ResumenMallaGenerada resumenComp;
    check(assets::crearMallaObj(compuesto, spec, resumenComp, error),
          "crearMallaObj genera malla multi-parte");
    check(resumenComp.partes == 3 && resumenComp.triangulos > 40 && fs::exists(compuesto),
          "malla multi-parte reporta 3 partes y triangulos esperados");
}

void probarSonidosYMusica() {
    CarpetaTemporal tmp("funshi_assets_audio");
    std::string error;

    assets::ParametrosSonido p;
    check(assets::ondaDesdeTexto("square", p.onda) && p.onda == assets::OndaSonido::Cuadrada,
          "ondaDesdeTexto reconoce 'square'");
    p.frecuencia = 660.0;
    p.frecuenciaFinal = 330.0;
    p.duracion = 0.25;
    p.volumen = 0.7;

    const fs::path wav = tmp.ruta / "disparo.wav";
    check(assets::crearSonido(wav, p, error), "crearSonido genera WAV con barrido");
    const auto info = assets::describirSonido(wav, error);
    check(!info.is_null() && std::fabs(info.value("durationSeconds", 0.0) - 0.25) < 0.01 &&
              !info.value("silent", true) && info.value("envelope", "").size() == 20,
          "describirSonido verifica duracion, volumen y envolvente");

    const fs::path musica = tmp.ruta / "tema.wav";
    const nlohmann::json specMusica = {
        {"bpm", 120},
        {"bars", 1},
        {"sampleRate", 22050},
        {"tracks",
         {
             {{"instrument", "kick"}, {"volume", 0.8}, {"pattern", "x...x...x...x..."}},
             {{"instrument", "bass"},
              {"volume", 0.6},
              {"notes",
               {
                   {{"step", 0}, {"note", "C2"}, {"len", 4}, {"vel", 0.9}},
                   {{"step", 8}, {"note", "G2"}, {"len", 4}, {"vel", 0.9}},
               }}},
         }},
    };
    assets::ResumenMusicaGenerada resMus;
    check(assets::crearMusicaWav(musica, specMusica, resMus, error),
          "crearMusicaWav sintetiza pista multi-instrumento");
    check(resMus.pistas == 2 && resMus.notas >= 6 && resMus.duracionSegundos > 1.5 && fs::exists(musica),
          "resumen de musica coincide con pistas, notas y duracion");
    const auto infoMus = assets::describirSonido(musica, error);
    check(!infoMus.is_null() && !infoMus.value("silent", true),
          "el WAV musical generado no es silencioso");
}

void probarTerrenos() {
    CarpetaTemporal tmp("funshi_assets_terrain");
    std::string error;

    // 1. Validacion de resoluciones 2^n + 1 configurables (33..4097).
    check(assets::esResolucionTerrenoValida(33) && assets::esResolucionTerrenoValida(65) &&
              assets::esResolucionTerrenoValida(513) && assets::esResolucionTerrenoValida(2049) &&
              assets::esResolucionTerrenoValida(4097),
          "esResolucionTerrenoValida acepta todas las resoluciones 2^n + 1 entre 33 y 4097");
    check(!assets::esResolucionTerrenoValida(64) && !assets::esResolucionTerrenoValida(100) &&
              !assets::esResolucionTerrenoValida(17) && !assets::esResolucionTerrenoValida(8193),
          "esResolucionTerrenoValida rechaza resoluciones fuera de rango o no 2^n + 1");

    // 2. Generacion determinista con erosion termica + hidraulica de Beyer.
    assets::ParametrosGeneracionTerreno p;
    check(assets::cargarPresetTerreno("montanas", p), "cargarPresetTerreno reconoce 'montanas'");
    p.resolucion = 65;
    p.tamanoMundo[0] = 128.0f;
    p.tamanoMundo[1] = 40.0f;
    p.tamanoMundo[2] = 128.0f;
    p.tamanoChunk = 32;
    p.semilla = 2026u;
    p.iteracionesTermicas = 6;
    p.gotasHidraulicas = 4000;

    assets::DatosTerrenoAsset t1, t2;
    assets::ResumenTerrenoGenerado r1, r2;
    check(assets::generarTerreno(p, t1, r1, error), "generarTerreno genera montanas con erosion");
    check(assets::generarTerreno(p, t2, r2, error), "generarTerreno repite con misma semilla");
    check(t1.heightmap == t2.heightmap && t1.splatmap == t2.splatmap,
          "generarTerreno es 100% determinista para una misma semilla");
    check(r1.chunksPorLado == 2 && r1.alturaMaxMundo > r1.alturaMinMundo + 5.0f,
          "el terreno tiene relieve real y 2 chunks por lado (64 / 32)");

    // Verificar que el auto-splatmap suma exactamente 255 en cada texel y hay flujo acumulado.
    bool sumaOk = true;
    for (std::size_t i = 0; i < t1.splatmap.size(); i += 4) {
        const int s = t1.splatmap[i] + t1.splatmap[i + 1] + t1.splatmap[i + 2] + t1.splatmap[i + 3];
        if (s != 255) {
            sumaOk = false;
            break;
        }
    }
    check(sumaOk, "auto-splatmap RGBA8 normaliza cada texel exactamente a 255");

    bool hayFlujo = false;
    for (std::uint8_t f : t1.mapaFlujo) {
        if (f > 20) {
            hayFlujo = true;
            break;
        }
    }
    check(hayFlujo, "la erosion hidraulica de Beyer acumula caudal en mapaFlujo");

    // 3. Round-trip binario .ftern (con un hueco marcado) + describirTerreno.
    t1.holemap[10] = 0u;
    t1.holemap[11] = 0u;
    const fs::path archivoFtern = tmp.ruta / "montanas.ftern";
    check(assets::guardarTerrenoFtern(archivoFtern, t1, error), "guardarTerrenoFtern escribe .ftern comprimido");
    assets::DatosTerrenoAsset leido;
    check(assets::cargarTerrenoFtern(archivoFtern, leido, error), "cargarTerrenoFtern descomprime .ftern");
    check(leido.resolucion == t1.resolucion && leido.heightmap == t1.heightmap &&
              leido.splatmap == t1.splatmap && leido.holemap == t1.holemap &&
              leido.mapaFlujo == t1.mapaFlujo && leido.mapaVegetacion == t1.mapaVegetacion,
          "round-trip .ftern preserva bit a bit todos los mapas incluyendo huecos");

    const auto desc = assets::describirTerreno(archivoFtern, error);
    check(!desc.is_null() && desc.value("resolution", 0) == 65 && desc.value("holeCount", 0) == 2 &&
              desc.value("chunksPerSide", 0) == 2,
          "describirTerreno reporta resolucion, huecos y chunks correctamente");

    // 3b. Splatmap con mas de 4 canales (capas agregadas por un editor): se
    // guarda como v2 y se lee igual; con 4 sigue saliendo v1.
    check(desc.value("version", 0) == 1 && desc.value("splatChannels", 0) == 4,
          "con 4 canales el .ftern sigue siendo v1");
    assets::DatosTerrenoAsset ocho = t1;
    ocho.canalesSplat = 8;
    ocho.splatmap.assign(t1.splatmap.size() * 2u, 0u);
    for (std::size_t i = 0; i < t1.splatmap.size() / 4u; ++i) ocho.splatmap[i * 8u + 6u] = 255u;
    const fs::path archivoOcho = tmp.ruta / "ocho.ftern";
    assets::DatosTerrenoAsset leidoOcho;
    check(assets::guardarTerrenoFtern(archivoOcho, ocho, error) &&
              assets::cargarTerrenoFtern(archivoOcho, leidoOcho, error) &&
              leidoOcho.canalesSplat == 8 && leidoOcho.splatmap == ocho.splatmap &&
              leidoOcho.heightmap == ocho.heightmap && leidoOcho.holemap == ocho.holemap,
          "round-trip .ftern v2 con 8 canales de splatmap");
    const auto descOcho = assets::describirTerreno(archivoOcho, error);
    check(!descOcho.is_null() && descOcho.value("version", 0) == 2 &&
              descOcho.value("splatChannels", 0) == 8 &&
              descOcho["layerCoveragePercent"].value("layer6", 0.0) > 99.0,
          "describirTerreno informa los canales y la cobertura de las capas extra");
    ocho.canalesSplat = 6;
    check(!assets::guardarTerrenoFtern(archivoOcho, ocho, error),
          "los canales del splatmap tienen que ser multiplo de 4");

    // 4. Redimensionamiento dinamico (65 -> 129) preservando rango y huecos.
    assets::DatosTerrenoAsset redim;
    check(assets::redimensionarTerreno(t1, 129, redim, error),
          "redimensionarTerreno re-muestrea de 65 a 129");
    check(redim.resolucion == 129 && redim.heightmap.size() == 129u * 129u &&
              std::fabs(redim.alturaMundoBilineal(0.5f, 0.5f) - t1.alturaMundoBilineal(0.5f, 0.5f)) < 0.5f,
          "redimensionarTerreno conserva la altura en el centro");

    // 5. Exportaciones RAW16 y vistas PNG.
    const fs::path raw16 = tmp.ruta / "alturas.raw";
    const fs::path preview = tmp.ruta / "preview.png";
    const fs::path splatPng = tmp.ruta / "splat.png";
    const fs::path hPng = tmp.ruta / "height.png";
    check(assets::exportarHeightmapRaw16(raw16, t1, error), "exportarHeightmapRaw16 escribe 16-bit RAW");
    assets::DatosTerrenoAsset importado;
    check(assets::importarHeightmapRaw16(raw16, 65, importado, error) &&
              importado.heightmap == t1.heightmap,
          "importarHeightmapRaw16 recupera exactamente el heightmap 16-bit");
    check(assets::exportarPreviewTerrenoPng(preview, t1, error) && fs::exists(preview),
          "exportarPreviewTerrenoPng genera vista sombreada PNG");
    check(assets::exportarSplatmapPng(splatPng, t1, error) && fs::exists(splatPng),
          "exportarSplatmapPng genera splatmap PNG");
    check(assets::exportarHeightmapPng8(hPng, t1, error) && fs::exists(hPng),
          "exportarHeightmapPng8 genera heightmap PNG");
}

void probarPixelArtYRegistro() {
    CarpetaTemporal tmp("funshi_assets_pixel");
    std::string error;

    // 1. Hex y presets de paleta.
    assets::ColorRgb8 col;
    check(assets::parsearColorHex("#f77622", col) && col.r == 0xf7 && col.g == 0x76 && col.b == 0x22 &&
              assets::colorAHex(col) == "#f77622",
          "parsearColorHex y colorAHex hacen round-trip exacto");
    std::vector<std::string> pal;
    check(assets::paletaPreset("endesga16", pal) && pal.size() == 16 &&
              assets::nombresPresetsPaleta().size() >= 5,
          "presets de paleta disponibles y validos");

    // 2. Renderizado determinista de lienzo con primitivas, outline, mirror y preview.
    const fs::path spritePng = tmp.ruta / "espada.png";
    const fs::path previewPng = tmp.ruta / "espada_preview.png";
    nlohmann::json spec = {
        {"width", 16},
        {"height", 16},
        {"palette", {"#181425", "#8b9bb4", "#e43b44", "#feae34", "#63c74d"}},
        {"ops",
         {
             {{"op", "fill_rect"}, {"x1", 2}, {"y1", 2}, {"x2", 5}, {"y2", 12}, {"color", 1}},
             {{"op", "line"}, {"x1", 6}, {"y1", 3}, {"x2", 7}, {"y2", 12}, {"color", 2}},
             {{"op", "circle"}, {"cx", 4}, {"cy", 4}, {"radius", 2}, {"fill", true}, {"color", 3}},
             {{"op", "voronoi"}, {"x1", 2}, {"y1", 8}, {"x2", 6}, {"y2", 12}, {"colors", {1, 4}}, {"numPoints", 4}, {"seed", 7}},
             {{"op", "mirror"}, {"axis", "horizontal"}},
             {{"op", "outline"}, {"color", 0}},
         }},
        {"previewOutput", previewPng.string()},
        {"previewSize", 128},
        {"previewGrid", true},
        {"includeGrid", true},
        {"includePixelData", true},
    };
    const auto r1 = assets::renderizarCanvasPixelArt(spritePng, spec, error);
    check(!r1.is_null() && fs::exists(spritePng) && fs::exists(previewPng) &&
              r1.value("opsApplied", 0) == 6 && r1["grid"].size() == 16 &&
              r1["pixelData"].size() == 16,
          "renderizarCanvasPixelArt ejecuta primitivas, preview y grilla ASCII");
    // Determinismo: segunda corrida produce exactamente la misma matriz pixelData.
    const auto r2 = assets::renderizarCanvasPixelArt(tmp.ruta / "espada2.png", spec, error);
    check(!r2.is_null() && r1["pixelData"] == r2["pixelData"],
          "renderizarCanvasPixelArt es 100% determinista");

    // 3. Downscale 8x CellMode (simulando salida de Pixel Art XL 64x64 -> 8x8 con ruido de 1px).
    const fs::path raw64 = tmp.ruta / "sdxl_64.png";
    std::vector<std::uint8_t> rgba64(64u * 64u * 4u, 255u);
    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 64; ++x) {
            const int gx = x / 8;
            const int gy = y / 8;
            const bool borde = (gx == 0 || gx == 7 || gy == 0 || gy == 7);
            std::uint8_t r = borde ? 240 : 40;
            std::uint8_t g = borde ? 240 : 180;
            std::uint8_t b = borde ? 240 : 60;
            // Inyectar ruido aislado en la esquina de cada celda 8x8: CellMode debe ignorarlo.
            if ((x % 8) == 0 && (y % 8) == 0 && !borde) {
                r = 255; g = 0; b = 255;
            }
            auto* p = &rgba64[(static_cast<std::size_t>(y) * 64u + static_cast<std::size_t>(x)) * 4u];
            p[0] = r; p[1] = g; p[2] = b; p[3] = 255;
        }
    }
    check(assets::guardarPngRgba(raw64, 64, 64, rgba64.data(), error),
          "guardarPngRgba crea imagen sintetica 64x64 para prueba de cuantizacion");

    const auto palExtraida = assets::extraerPaleta(raw64, 4, error);
    check(!palExtraida.is_null() && palExtraida.value("count", 0) >= 2 &&
              palExtraida.value("count", 0) <= 4,
          "extraerPaleta Median-Cut devuelve colores dominantes");

    const fs::path quant8 = tmp.ruta / "quant_8x8.png";
    assets::OpcionesCuantizacionPixelArt qOpts;
    qOpts.scaleFactor = 8;
    qOpts.modo = assets::ModoCuantizacion::CellMode;
    qOpts.maxColors = 4;
    qOpts.limpiezaFondo = assets::LimpiezaFondo::BorderFlood;
    qOpts.toleranciaFondo = 20;
    qOpts.incluirPixelData = true;
    const auto qRes = assets::cuantizarPixelArt(raw64, quant8, qOpts, error);
    check(!qRes.is_null() && qRes.value("width", 0) == 8 && qRes.value("height", 0) == 8 &&
              fs::exists(quant8),
          "cuantizarPixelArt reduce 8x con CellMode y BorderFlood");
    // Borde exterior transparente (-1) e interior opaco (>= 0).
    check(!qRes.is_null() && qRes["pixelData"][0][0].get<int>() == -1 &&
              qRes["pixelData"][3][3].get<int>() >= 0,
          "BorderFlood limpia el borde y preserva el interior limpio de ruido");

    // 4. Autotiles 16 variantes + spritesheet 4x4 + JSON Tiled validado por validarTilesetJson.
    const fs::path tileBase = tmp.ruta / "bloque_base.png";
    nlohmann::json tileSpec = {
        {"width", 16},
        {"height", 16},
        {"palettePreset", "terreno16"},
        {"ops",
         {
             {{"op", "fill_rect"}, {"x1", 0}, {"y1", 0}, {"x2", 15}, {"y2", 15}, {"color", 3}},
             {{"op", "noise_rect"}, {"x1", 0}, {"y1", 0}, {"x2", 15}, {"y2", 15}, {"colors", {2, 3, 4}}, {"seed", 11}},
         }},
    };
    check(!assets::renderizarCanvasPixelArt(tileBase, tileSpec, error).is_null(),
          "tile base 16x16 creado para autotiles");

    assets::OpcionesAutotile16 atOpts;
    atOpts.prefijo = "tierra";
    atOpts.nombreTileset = "tierra_autotile";
    atOpts.directorioIndividuales = tmp.ruta / "tiles";
    atOpts.rutaSpritesheet = tmp.ruta / "tierra_sheet.png";
    atOpts.rutaTilesetJson = tmp.ruta / "tierra_sheet.json";
    const auto atRes = assets::generarAutotiles16(tileBase, atOpts, error);
    check(!atRes.is_null() && atRes.value("variantCount", 0) == 16 &&
              atRes["files"].size() == 16 && fs::exists(atOpts.rutaSpritesheet) &&
              fs::exists(atOpts.rutaTilesetJson),
          "generarAutotiles16 genera 16 PNGs, spritesheet 4x4 y JSON Tiled");

    const auto valTiled = assets::validarTilesetJson(atOpts.rutaTilesetJson, error);
    check(!valTiled.is_null() && valTiled.value("valid", false) &&
              valTiled.value("expectedTileCount", 0) == 16 && valTiled.value("expectedColumns", 0) == 4,
          "el tileset JSON generado por generarAutotiles16 pasa validarTilesetJson");

    // 5. Registro atomico de FunshiAssets en FUNSHI_HOME/registry/assets.json.
    const fs::path fakeHome = tmp.ruta / "funshi_home";
    check(assets::registrarAssetsEnEcosistema(tmp.ruta / "FunshiAssets", "0.2.0", fakeHome, error),
          "registrarAssetsEnEcosistema escribe registry/assets.json");
    const fs::path regFile = fakeHome / "registry" / "assets.json";
    check(fs::exists(regFile), "registry/assets.json existe en disco");
    if (fs::exists(regFile)) {
        std::ifstream f(regFile);
        const auto j = nlohmann::json::parse(f, nullptr, false);
        check(!j.is_discarded() && j.value("schemaVersion", 0) == 1 &&
                  j.value("tool", "") == "assets" && j.value("transport", "") == "jsonl-stdio",
              "registry/assets.json cumple el contrato FUNSHI_HOME v1");
    }

    // 6. Descubrimiento de worker headless de FunshiEngineAI (`registry/ai.json`).
    const fs::path fakeAi = tmp.ruta / "fake_ai_worker.sh";
    {
        std::ofstream f(fakeAi);
        f << "#!/bin/sh\necho '{\"id\":1,\"ok\":true,\"result\":{\"worker\":\"FunshiEngineAI\",\"mode\":\"agent\"}}'\n";
    }
    {
        std::ofstream f(fakeHome / "registry" / "ai.json");
        nlohmann::json aiReg = {
            {"schemaVersion", 1},
            {"tool", "ai"},
            {"version", "1.2.0"},
            {"executable", fakeAi.string()},
            {"command", fakeAi.string()},
            {"args", {"--asset-worker"}},
            {"transport", "jsonl-stdio"},
            {"capabilities", {"pixel.agent", "pixel.diffusion", "pixel.hybrid"}},
        };
        f << aiReg.dump(2);
    }
    assets::RegistroWorkerAi worker;
    check(assets::descubrirWorkerAi(fakeHome, worker, error) &&
              worker.transport == "jsonl-stdio" && worker.capabilities.size() == 3,
          "descubrirWorkerAi lee registry/ai.json con --asset-worker y capabilities");
}

}  // namespace

int main() {
    probarImagenes();
    probarTexturasYSkybox();
    probarMallas();
    probarSonidosYMusica();
    probarTerrenos();
    probarPixelArtYRegistro();

    if (gFallos > 0) {
        std::cerr << gFallos << " pruebas fallaron.\n";
        return 1;
    }
    std::cout << "Todas las pruebas de FunshiEngineAssets pasaron.\n";
    return 0;
}
