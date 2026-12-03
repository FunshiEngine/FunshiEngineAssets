/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
// Imagenes de assets: generar formas simples en PNG (sprites de un color,
// circulos, marcos) y describir una imagen en texto para quien no puede verla
// (tamano, colores dominantes con nombre y una vista en caracteres).
#ifndef FUNSHI_ASSETS_IMAGENES_ASSET_H
#define FUNSHI_ASSETS_IMAGENES_ASSET_H

#include <nlohmann/json.hpp>

#include <cstdint>
#include <filesystem>
#include <string>

namespace funshi::assets {

// Color RGBA con componentes entre 0 y 1.
struct ColorRgba {
    float r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;
};

// Formas que sabe dibujar crearImagen.
enum class FormaImagen { Rectangulo, Circulo, Triangulo, Marco, Pacman, Anillo };

// Opciones extra de forma (grosor de marco/anillo en pixeles, angulo de boca).
struct OpcionesFormaImagen {
    int bordePx = 0;            // 0 = automatico (min(w, h) / 8)
    float anguloBoca = 55.0f;   // grados (para FormaImagen::Pacman)
};

// "rect"/"rectangulo"/"cuadrado", "circle"/"circulo", "triangle"/"triangulo",
// "frame"/"marco", "pacman"/"wedge", "ring"/"anillo"; false si no la reconoce.
bool formaDesdeTexto(const std::string& texto, FormaImagen& forma);
const char* nombreForma(FormaImagen forma);

// Nombre en espanol del color basico mas cercano ("blanco", "rojo"...).
std::string nombreColor(const ColorRgba& c);

// Color desde JSON: [r,g,b] o [r,g,b,a] en 0..1 (o 0..255 si algun valor
// pasa de 1), o un nombre basico ("rojo", "white"). false si no es valido.
bool colorDesdeJson(const nlohmann::json& valor, ColorRgba& color);

// Codifica un buffer RGBA8 (fila 0 arriba) a un archivo PNG en `destino`.
bool guardarPngRgba(const std::filesystem::path& destino, int ancho, int alto,
                    const std::uint8_t* pixelesRgba, std::string& error);

// Escribe un PNG RGBA de ancho x alto con la forma en `color` sobre `fondo`.
bool crearImagen(const std::filesystem::path& destino, int ancho, int alto, FormaImagen forma,
                 const ColorRgba& color, const ColorRgba& fondo, std::string& error,
                 const OpcionesFormaImagen& opciones = {});

// Describe una imagen (png, jpg, tga, bmp...):
//   {width, height, channels, hasAlpha, averageColor, colors:[{key, rgba, name, percent}],
//    opaqueBounds:{x,y,width,height} | null, preview:[filas], previewLegend}
// La vista usa una letra por color dominante y "." para lo transparente.
nlohmann::json describirImagen(const std::filesystem::path& archivo, std::string& error);

}  // namespace funshi::assets

namespace funshi::recursos {
using namespace funshi::assets;
}  // namespace funshi::recursos

#endif  // FUNSHI_ASSETS_IMAGENES_ASSET_H
