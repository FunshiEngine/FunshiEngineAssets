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

}  // namespace

int main() {
    probarImagenes();
    probarTexturasYSkybox();
    probarMallas();
    probarSonidosYMusica();

    if (gFallos > 0) {
        std::cerr << gFallos << " pruebas fallaron.\n";
        return 1;
    }
    std::cout << "Todas las pruebas de FunshiEngineAssets pasaron.\n";
    return 0;
}
