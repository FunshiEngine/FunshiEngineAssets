/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
// Motor determinista de pixel art: lienzo indexado por paleta con primitivas
// de dibujo, ruido y Voronoi; extraccion de paleta Median-Cut; downscale y
// cuantizacion pixel-perfect (8x Nearest / CellMode); y generador de 16
// variantes autotile con exportacion a spritesheet y JSON Tiled.
#ifndef FUNSHI_ASSETS_PIXEL_ART_ASSET_H
#define FUNSHI_ASSETS_PIXEL_ART_ASSET_H

#include <nlohmann/json.hpp>

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace funshi::assets {

struct ColorRgb8 {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    std::uint8_t a = 255;
};

struct CanvasPixelArt {
    int ancho = 16;
    int alto = 16;
    std::vector<ColorRgb8> paleta;
    // Tamanio ancho * alto (fila 0 arriba). -1 = transparente; 0..N-1 = indice de paleta.
    std::vector<int> pixeles;

    void inicializar(int w, int h, const std::vector<ColorRgb8>& pal, int valorInicial = -1);
    int obtenerPixel(int x, int y) const;
    bool asignarPixel(int x, int y, int indiceColor);
    std::vector<std::uint8_t> aRgba8() const;
    std::vector<std::string> aGrillaAscii() const;
    nlohmann::json aJsonPixelData() const;
};

enum class ModoCuantizacion {
    Nearest,
    CellMode,
    BoxThenQuantize,
};

enum class MetricaColor {
    Rgb,
    Redmean,
};

enum class ModoDither {
    Ninguno,
    Bayer4,
};

enum class LimpiezaFondo {
    Ninguna,
    BorderFlood,
    ChromaKey,
};

struct OpcionesCuantizacionPixelArt {
    int scaleFactor = 0;        // >0 divide ancho y alto por scaleFactor (ej. 8 para Pixel Art XL)
    int targetWidth = 0;        // alternativa a scaleFactor
    int targetHeight = 0;
    ModoCuantizacion modo = ModoCuantizacion::CellMode;
    std::vector<ColorRgb8> paleta;  // si esta vacia y maxColors > 0, se extrae por Median-Cut
    int maxColors = 16;             // 0 = conservar colores tras downscale sin reducir paleta
    MetricaColor metrica = MetricaColor::Redmean;
    ModoDither dither = ModoDither::Ninguno;
    LimpiezaFondo limpiezaFondo = LimpiezaFondo::Ninguna;
    int toleranciaFondo = 24;
    ColorRgb8 chromaKey{255, 0, 255, 255};
    bool incluirPixelData = false;
    bool incluirGrillaAscii = false;
};

struct OpcionesAutotile16 {
    std::string prefijo = "tile";
    std::filesystem::path directorioIndividuales;  // opcional: escribe <prefijo>_00.png..15.png
    std::filesystem::path rutaSpritesheet;         // opcional: escribe hoja 4x4
    std::filesystem::path rutaTilesetJson;         // opcional: escribe JSON Tiled valido
    std::string nombreTileset = "autotile";
    bool esquinasRedondeadas = true;
};

// Parsea "#rgb", "#rrggbb", "#rrggbbaa" (con o sin '#').
bool parsearColorHex(const std::string& texto, ColorRgb8& salida);
std::string colorAHex(const ColorRgb8& color);

// Presets deterministas de paletas de videojuegos.
std::vector<std::string> nombresPresetsPaleta();
bool paletaPreset(const std::string& nombre, std::vector<std::string>& coloresHex);

// Aplica un arreglo JSON de operaciones sobre `canvas`:
//   pixel, pixels, fill_rect, fill_row, fill_column, line, circle, ellipse,
//   triangle, rotated_rect, flood_fill, noise_rect, noise_circle, voronoi,
//   outline, mirror.
bool aplicarOperacionesPixelArt(CanvasPixelArt& canvas, const nlohmann::json& ops,
                                int& operacionesAplicadas, std::string& error);

// Renderiza un lienzo de pixel art definido por `spec` a PNG en `destinoPng`.
// Soporta `width`, `height`, `palette` (o `palettePreset`), `baseImage`, `pixelData`,
// `ops`, `previewOutput`, `previewSize`, `previewGrid`, `includeGrid`, `includePixelData`.
// Devuelve metadata JSON o null en caso de error.
nlohmann::json renderizarCanvasPixelArt(const std::filesystem::path& destinoPng,
                                        const nlohmann::json& spec, std::string& error);

// Extrae una paleta dominante de hasta `maxColors` (2..64) colores ordenados por luminancia
// usando Median-Cut determinista sobre los pixeles opacos de `origen`.
nlohmann::json extraerPaleta(const std::filesystem::path& origen, int maxColors, std::string& error);

// Reduce y cuantiza una imagen (salida de difusion Pixel Art XL o foto) a pixel art nitido.
nlohmann::json cuantizarPixelArt(const std::filesystem::path& origen,
                                 const std::filesystem::path& destinoPng,
                                 const OpcionesCuantizacionPixelArt& opciones, std::string& error);

// Genera las 16 variantes autotile (mascaras de 4 bits N=1, E=2, S=4, O=8) a partir de un
// tile base (mascara 15). Conserva estrictamente los colores de la paleta del tile base.
nlohmann::json generarAutotiles16(const std::filesystem::path& tileBasePng,
                                  const OpcionesAutotile16& opciones, std::string& error);

nlohmann::json generarAutotiles16DesdeCanvas(const CanvasPixelArt& tileBase,
                                             const OpcionesAutotile16& opciones, std::string& error);

}  // namespace funshi::assets

namespace funshi::recursos {
using namespace funshi::assets;
}  // namespace funshi::recursos

#endif  // FUNSHI_ASSETS_PIXEL_ART_ASSET_H
