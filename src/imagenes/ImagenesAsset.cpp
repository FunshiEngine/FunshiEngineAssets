/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
#include "funshi_assets/ImagenesAsset.h"

#include <miniz/miniz.h>
#include <stb_image/stb_image.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <map>
#include <memory>
#include <vector>

namespace funshi::assets {

namespace fs = std::filesystem;

namespace {

struct ColorConNombre {
    const char* nombre;
    const char* alias;  // nombre en inglés, también aceptado en colorDesdeJson
    float r, g, b;
};

// Colores básicos para nombrar lo que hay en una imagen.
const std::array<ColorConNombre, 14>& coloresBasicos() {
    static const std::array<ColorConNombre, 14> c = {{
        {"negro", "black", 0.0f, 0.0f, 0.0f},
        {"blanco", "white", 1.0f, 1.0f, 1.0f},
        {"gris", "gray", 0.5f, 0.5f, 0.5f},
        {"gris oscuro", "darkgray", 0.25f, 0.25f, 0.25f},
        {"gris claro", "lightgray", 0.78f, 0.78f, 0.78f},
        {"rojo", "red", 0.9f, 0.1f, 0.1f},
        {"verde", "green", 0.1f, 0.75f, 0.2f},
        {"azul", "blue", 0.15f, 0.3f, 0.9f},
        {"amarillo", "yellow", 0.95f, 0.9f, 0.15f},
        {"naranja", "orange", 1.0f, 0.55f, 0.1f},
        {"cian", "cyan", 0.1f, 0.85f, 0.9f},
        {"magenta", "magenta", 0.9f, 0.15f, 0.85f},
        {"violeta", "purple", 0.5f, 0.2f, 0.7f},
        {"marrón", "brown", 0.5f, 0.3f, 0.12f},
    }};
    return c;
}

std::string minusculas(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

float limitar(float v) { return std::max(0.0f, std::min(1.0f, v)); }

std::uint8_t aByte(float v) { return static_cast<std::uint8_t>(std::lround(limitar(v) * 255.0f)); }

// ¿El centro del píxel (x, y) cae dentro de la forma?
bool dentroDeForma(FormaImagen forma, int x, int y, int ancho, int alto, const OpcionesFormaImagen& op) {
    const float px = (static_cast<float>(x) + 0.5f) / static_cast<float>(ancho);  // 0..1
    const float py = (static_cast<float>(y) + 0.5f) / static_cast<float>(alto);
    const int ladoMin = std::min(ancho, alto);
    const int grosor = op.bordePx > 0 ? std::min(ladoMin / 2, op.bordePx) : std::max(1, ladoMin / 8);
    switch (forma) {
        case FormaImagen::Rectangulo:
            return true;
        case FormaImagen::Circulo: {
            const float dx = px - 0.5f, dy = py - 0.5f;
            return dx * dx + dy * dy <= 0.25f;
        }
        case FormaImagen::Triangulo:
            // Punta arriba, base abajo (y crece hacia abajo en la imagen).
            return std::fabs(px - 0.5f) <= py * 0.5f;
        case FormaImagen::Marco:
            return x < grosor || y < grosor || x >= ancho - grosor || y >= alto - grosor;
        case FormaImagen::Pacman: {
            const float dx = px - 0.5f, dy = py - 0.5f;
            const float r2 = dx * dx + dy * dy;
            if (r2 > 0.25f) return false;
            if (op.anguloBoca <= 0.1f) return true;
            const float mediaBocaRad = (std::min(359.0f, op.anguloBoca) * 0.5f) * 3.14159265f / 180.0f;
            const float ang = std::fabs(std::atan2(dy, dx));
            return ang >= mediaBocaRad;
        }
        case FormaImagen::Anillo: {
            const float dx = px - 0.5f, dy = py - 0.5f;
            const float r = std::sqrt(dx * dx + dy * dy);
            const float grosorNorm = static_cast<float>(grosor) / static_cast<float>(std::max(1, ladoMin));
            const float rInterno = std::max(0.0f, 0.5f - grosorNorm);
            return r <= 0.5f && r >= rInterno;
        }
    }
    return false;
}

nlohmann::json rgbaJson(const ColorRgba& c) {
    const auto redondear = [](float v) { return std::round(v * 100.0f) / 100.0f; };
    return nlohmann::json::array({redondear(c.r), redondear(c.g), redondear(c.b), redondear(c.a)});
}

float distancia2(const ColorRgba& a, const ColorRgba& b) {
    const float dr = a.r - b.r, dg = a.g - b.g, db = a.b - b.b;
    return dr * dr + dg * dg + db * db;
}

}  // namespace

bool formaDesdeTexto(const std::string& texto, FormaImagen& forma) {
    const std::string t = minusculas(texto);
    if (t.empty() || t == "rect" || t == "rectangle" || t == "rectangulo" || t == "rectángulo" || t == "cuadrado" ||
        t == "square" || t == "box" || t == "caja") {
        forma = FormaImagen::Rectangulo;
    } else if (t == "circle" || t == "circulo" || t == "círculo" || t == "ellipse" || t == "elipse" || t == "bola" ||
               t == "ball") {
        forma = FormaImagen::Circulo;
    } else if (t == "triangle" || t == "triangulo" || t == "triángulo") {
        forma = FormaImagen::Triangulo;
    } else if (t == "frame" || t == "marco" || t == "borde" || t == "border") {
        forma = FormaImagen::Marco;
    } else if (t == "pacman" || t == "wedge" || t == "boca") {
        forma = FormaImagen::Pacman;
    } else if (t == "ring" || t == "anillo" || t == "aro") {
        forma = FormaImagen::Anillo;
    } else {
        return false;
    }
    return true;
}

const char* nombreForma(FormaImagen forma) {
    switch (forma) {
        case FormaImagen::Rectangulo: return "rect";
        case FormaImagen::Circulo: return "circle";
        case FormaImagen::Triangulo: return "triangle";
        case FormaImagen::Marco: return "frame";
        case FormaImagen::Pacman: return "pacman";
        case FormaImagen::Anillo: return "ring";
    }
    return "rect";
}

std::string nombreColor(const ColorRgba& c) {
    const ColorConNombre* mejor = nullptr;
    float mejorDist = 0.0f;
    for (const auto& base : coloresBasicos()) {
        const float d = distancia2(c, ColorRgba{base.r, base.g, base.b, 1.0f});
        if (!mejor || d < mejorDist) {
            mejor = &base;
            mejorDist = d;
        }
    }
    std::string nombre = mejor ? mejor->nombre : "gris";
    if (c.a < 0.95f) nombre += " semitransparente";
    return nombre;
}

bool colorDesdeJson(const nlohmann::json& valor, ColorRgba& color) {
    if (valor.is_string()) {
        const std::string t = minusculas(valor.get<std::string>());
        if (t == "transparente" || t == "transparent") {
            color = {0.0f, 0.0f, 0.0f, 0.0f};
            return true;
        }
        for (const auto& base : coloresBasicos()) {
            if (t == base.nombre || t == base.alias) {
                color = {base.r, base.g, base.b, 1.0f};
                return true;
            }
        }
        return false;
    }
    if (!valor.is_array() || valor.size() < 3 || valor.size() > 4) return false;
    float v[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    bool escala255 = false;
    for (std::size_t i = 0; i < valor.size(); ++i) {
        if (!valor[i].is_number()) return false;
        v[i] = valor[i].get<float>();
        if (v[i] < 0.0f) return false;
        if (v[i] > 1.0f) escala255 = true;
    }
    if (escala255) {
        for (std::size_t i = 0; i < valor.size(); ++i) v[i] /= 255.0f;
    }
    color = {limitar(v[0]), limitar(v[1]), limitar(v[2]), limitar(v[3])};
    return true;
}

bool guardarPngRgba(const fs::path& destino, int ancho, int alto, const std::uint8_t* pixelesRgba,
                    std::string& error) {
    if (!pixelesRgba || ancho < 1 || alto < 1) {
        error = "el ancho y el alto deben ser al menos 1 píxel";
        return false;
    }
    std::size_t largo = 0;
    void* png = tdefl_write_image_to_png_file_in_memory_ex(pixelesRgba, ancho, alto, 4, &largo,
                                                            MZ_DEFAULT_LEVEL, MZ_FALSE);
    if (!png) {
        error = "no se pudo codificar el PNG";
        return false;
    }
    std::unique_ptr<void, void (*)(void*)> liberar(png, mz_free);
    std::error_code ec;
    if (destino.has_parent_path()) fs::create_directories(destino.parent_path(), ec);
    std::ofstream salida(destino, std::ios::binary | std::ios::trunc);
    if (!salida) {
        error = "no se pudo escribir " + destino.string();
        return false;
    }
    salida.write(static_cast<const char*>(png), static_cast<std::streamsize>(largo));
    if (!salida) {
        error = "no se pudo escribir " + destino.string();
        return false;
    }
    return true;
}

bool crearImagen(const fs::path& destino, int ancho, int alto, FormaImagen forma, const ColorRgba& color,
                 const ColorRgba& fondo, std::string& error, const OpcionesFormaImagen& opciones) {
    if (ancho < 1 || alto < 1) {
        error = "el ancho y el alto deben ser al menos 1 píxel";
        return false;
    }
    std::vector<std::uint8_t> pixeles(static_cast<std::size_t>(ancho) * static_cast<std::size_t>(alto) * 4);
    for (int y = 0; y < alto; ++y) {
        for (int x = 0; x < ancho; ++x) {
            const ColorRgba& c = dentroDeForma(forma, x, y, ancho, alto, opciones) ? color : fondo;
            std::uint8_t* p = &pixeles[(static_cast<std::size_t>(y) * static_cast<std::size_t>(ancho) +
                                        static_cast<std::size_t>(x)) * 4];
            p[0] = aByte(c.r);
            p[1] = aByte(c.g);
            p[2] = aByte(c.b);
            p[3] = aByte(c.a);
        }
    }
    return guardarPngRgba(destino, ancho, alto, pixeles.data(), error);
}

nlohmann::json describirImagen(const fs::path& archivo, std::string& error) {
    int ancho = 0, alto = 0, canales = 0;
    // stbi_load con una ruta en UTF-8 falla en Windows: se lee el archivo a
    // memoria y se decodifica desde ahí.
    std::ifstream entrada(archivo, std::ios::binary);
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(entrada)), std::istreambuf_iterator<char>());
    if (bytes.empty()) {
        error = "no se pudo leer la imagen";
        return nullptr;
    }
    unsigned char* datos = stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()), &ancho, &alto,
                                                 &canales, 4);
    if (!datos) {
        const char* motivo = stbi_failure_reason();
        error = std::string("no se pudo decodificar la imagen") + (motivo ? std::string(": ") + motivo : "");
        return nullptr;
    }
    std::unique_ptr<unsigned char, void (*)(void*)> liberar(datos, stbi_image_free);
    const auto pixel = [&](int x, int y) {
        const unsigned char* p = datos + (static_cast<std::size_t>(y) * static_cast<std::size_t>(ancho) +
                                          static_cast<std::size_t>(x)) * 4;
        return ColorRgba{p[0] / 255.0f, p[1] / 255.0f, p[2] / 255.0f, p[3] / 255.0f};
    };

    // Estadísticas sobre una muestra (como mucho ~256k píxeles).
    const std::size_t total = static_cast<std::size_t>(ancho) * static_cast<std::size_t>(alto);
    const int paso = std::max(1, static_cast<int>(std::sqrt(static_cast<double>(total) / 262144.0)) + 1);
    double suma[3] = {0, 0, 0};
    std::size_t opacos = 0, muestras = 0;
    bool conAlfa = false;
    int minX = ancho, minY = alto, maxX = -1, maxY = -1;
    // Histograma de 4 niveles por canal: cuántos píxeles y su suma (para el promedio del grupo).
    struct Grupo {
        std::size_t n = 0;
        double r = 0, g = 0, b = 0, a = 0;
    };
    std::map<int, Grupo> grupos;
    for (int y = 0; y < alto; y += paso) {
        for (int x = 0; x < ancho; x += paso) {
            const ColorRgba c = pixel(x, y);
            ++muestras;
            if (c.a < 0.999f) conAlfa = true;
            if (c.a < 0.1f) continue;
            ++opacos;
            suma[0] += c.r;
            suma[1] += c.g;
            suma[2] += c.b;
            minX = std::min(minX, x);
            minY = std::min(minY, y);
            maxX = std::max(maxX, x);
            maxY = std::max(maxY, y);
            const int clave = (std::min(3, static_cast<int>(c.r * 4.0f)) << 4) |
                              (std::min(3, static_cast<int>(c.g * 4.0f)) << 2) | std::min(3, static_cast<int>(c.b * 4.0f));
            Grupo& gr = grupos[clave];
            ++gr.n;
            gr.r += c.r;
            gr.g += c.g;
            gr.b += c.b;
            gr.a += c.a;
        }
    }

    nlohmann::json out;
    out["width"] = ancho;
    out["height"] = alto;
    out["channels"] = canales;
    out["hasAlpha"] = conAlfa;
    out["transparentPercent"] =
        muestras ? std::round(100.0 * static_cast<double>(muestras - opacos) / static_cast<double>(muestras)) : 0.0;
    if (opacos > 0) {
        const ColorRgba promedio{static_cast<float>(suma[0] / static_cast<double>(opacos)),
                                 static_cast<float>(suma[1] / static_cast<double>(opacos)),
                                 static_cast<float>(suma[2] / static_cast<double>(opacos)), 1.0f};
        out["averageColor"] = {{"rgba", rgbaJson(promedio)}, {"name", nombreColor(promedio)}};
        // El paso de muestreo puede dejar fuera el último píxel del borde.
        out["opaqueBounds"] = {{"x", minX},
                               {"y", minY},
                               {"width", std::min(ancho, maxX + paso) - minX},
                               {"height", std::min(alto, maxY + paso) - minY}};
    } else {
        out["averageColor"] = nullptr;
        out["opaqueBounds"] = nullptr;
    }

    // Colores dominantes (hasta 6), con letra para la vista.
    std::vector<std::pair<std::size_t, ColorRgba>> dominantes;
    for (const auto& [clave, gr] : grupos) {
        (void)clave;
        const double n = static_cast<double>(gr.n);
        dominantes.push_back({gr.n, ColorRgba{static_cast<float>(gr.r / n), static_cast<float>(gr.g / n),
                                              static_cast<float>(gr.b / n), static_cast<float>(gr.a / n)}});
    }
    std::sort(dominantes.begin(), dominantes.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    if (dominantes.size() > 6) dominantes.resize(6);
    nlohmann::json colores = nlohmann::json::array();
    for (std::size_t i = 0; i < dominantes.size(); ++i) {
        colores.push_back({{"key", std::string(1, static_cast<char>('A' + i))},
                           {"rgba", rgbaJson(dominantes[i].second)},
                           {"name", nombreColor(dominantes[i].second)},
                           {"percent", std::round(100.0 * static_cast<double>(dominantes[i].first) /
                                                  static_cast<double>(std::max<std::size_t>(1, muestras)))}});
    }
    out["colors"] = colores;

    // Vista en caracteres: hasta 24 columnas; las celdas de texto son el
    // doble de altas que anchas, así que las filas se reducen a la mitad.
    const int columnas = std::max(1, std::min(24, ancho));
    const int filas = std::max(1, std::min(16, static_cast<int>(std::lround(static_cast<double>(alto) * columnas /
                                                                             ancho / 2.0))));
    nlohmann::json vista = nlohmann::json::array();
    for (int fy = 0; fy < filas; ++fy) {
        std::string linea;
        for (int fx = 0; fx < columnas; ++fx) {
            const int x0 = fx * ancho / columnas, x1 = std::max(x0 + 1, (fx + 1) * ancho / columnas);
            const int y0 = fy * alto / filas, y1 = std::max(y0 + 1, (fy + 1) * alto / filas);
            const int pasoX = std::max(1, (x1 - x0) / 4), pasoY = std::max(1, (y1 - y0) / 4);
            double r = 0, g = 0, b = 0, a = 0;
            int n = 0;
            for (int y = y0; y < y1; y += pasoY) {
                for (int x = x0; x < x1; x += pasoX) {
                    const ColorRgba c = pixel(x, y);
                    r += c.r * c.a;
                    g += c.g * c.a;
                    b += c.b * c.a;
                    a += c.a;
                    ++n;
                }
            }
            if (n == 0 || a / n < 0.25 || dominantes.empty()) {
                linea += '.';
                continue;
            }
            const ColorRgba celda{static_cast<float>(r / a), static_cast<float>(g / a), static_cast<float>(b / a), 1.0f};
            std::size_t mejor = 0;
            for (std::size_t i = 1; i < dominantes.size(); ++i) {
                if (distancia2(celda, dominantes[i].second) < distancia2(celda, dominantes[mejor].second)) mejor = i;
            }
            linea += static_cast<char>('A' + mejor);
        }
        vista.push_back(linea);
    }
    out["preview"] = vista;
    out["previewLegend"] = "cada letra es el color de \"colors\" con esa key; \".\" es transparente";
    return out;
}

nlohmann::json cortarSpritesheet(const fs::path& origen, const OpcionesCorteSpritesheet& opciones,
                                 const fs::path& directorioSalida, std::string& error) {
    std::ifstream entrada(origen, std::ios::binary);
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(entrada)), std::istreambuf_iterator<char>());
    if (bytes.empty()) {
        error = "no se pudo leer la imagen origen";
        return nullptr;
    }
    int ancho = 0, alto = 0, canales = 0;
    unsigned char* datos = stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()), &ancho, &alto,
                                                 &canales, 4);
    if (!datos) {
        const char* motivo = stbi_failure_reason();
        error = std::string("no se pudo decodificar la imagen") + (motivo ? std::string(": ") + motivo : "");
        return nullptr;
    }
    std::unique_ptr<unsigned char, void (*)(void*)> liberar(datos, stbi_image_free);

    const int margin = std::max(0, opciones.margin);
    const int spacing = std::max(0, opciones.spacing);
    const int utilW = ancho - 2 * margin;
    const int utilH = alto - 2 * margin;
    if (utilW < 1 || utilH < 1) {
        error = "el margen excede las dimensiones de la imagen";
        return nullptr;
    }

    int cols = opciones.cols;
    int rows = opciones.rows;
    int cellW = opciones.cellWidth;
    int cellH = opciones.cellHeight;

    if (cols > 0) {
        cellW = (utilW - spacing * (cols - 1)) / cols;
    } else if (cellW > 0) {
        cols = (utilW + spacing) / (cellW + spacing);
    } else {
        error = "especifica cols (>0) o cellWidth (>0)";
        return nullptr;
    }

    if (rows > 0) {
        cellH = (utilH - spacing * (rows - 1)) / rows;
    } else if (cellH > 0) {
        rows = (utilH + spacing) / (cellH + spacing);
    } else {
        error = "especifica rows (>0) o cellHeight (>0)";
        return nullptr;
    }

    if (cols < 1 || rows < 1 || cellW < 1 || cellH < 1) {
        error = "la grilla resultante no tiene celdas validas";
        return nullptr;
    }

    if (opciones.escribirPngs && directorioSalida.empty()) {
        error = "directorioSalida es obligatorio cuando escribirPngs=true";
        return nullptr;
    }

    const std::string prefijo = opciones.prefijo.empty() ? "frame" : opciones.prefijo;
    const auto redondear = [](double v) { return std::round(v * 100000.0) / 100000.0; };

    nlohmann::json frames = nlohmann::json::array();
    std::vector<std::uint8_t> subBuffer;
    if (opciones.escribirPngs) {
        subBuffer.resize(static_cast<std::size_t>(cellW) * static_cast<std::size_t>(cellH) * 4);
    }

    int idx = 0;
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            const int x0 = margin + c * (cellW + spacing);
            const int y0 = margin + r * (cellH + spacing);
            if (x0 + cellW > ancho || y0 + cellH > alto) {
                ++idx;
                continue;
            }
            bool vacio = true;
            for (int y = 0; y < cellH; ++y) {
                const unsigned char* srcRow =
                    datos + (static_cast<std::size_t>(y0 + y) * static_cast<std::size_t>(ancho) +
                             static_cast<std::size_t>(x0)) * 4;
                if (vacio) {
                    for (int x = 0; x < cellW; ++x) {
                        if (srcRow[x * 4 + 3] > 0) {
                            vacio = false;
                            break;
                        }
                    }
                }
                if (opciones.escribirPngs) {
                    std::copy_n(srcRow, static_cast<std::size_t>(cellW) * 4,
                                subBuffer.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(cellW) * 4);
                }
            }
            if (opciones.omitirVacios && vacio) {
                ++idx;
                continue;
            }

            const double u0 = static_cast<double>(x0) / static_cast<double>(ancho);
            const double v0 = static_cast<double>(y0) / static_cast<double>(alto);
            const double u1 = static_cast<double>(x0 + cellW) / static_cast<double>(ancho);
            const double v1 = static_cast<double>(y0 + cellH) / static_cast<double>(alto);

            nlohmann::json frame = {
                {"index", idx},
                {"col", c},
                {"row", r},
                {"x", x0},
                {"y", y0},
                {"width", cellW},
                {"height", cellH},
                {"uvRect", {redondear(u0), redondear(v0), redondear(u1), redondear(v1)}},
                {"empty", vacio},
            };

            if (opciones.escribirPngs) {
                const fs::path destino = directorioSalida / (prefijo + "_" + std::to_string(idx) + ".png");
                if (!guardarPngRgba(destino, cellW, cellH, subBuffer.data(), error)) {
                    return nullptr;
                }
                frame["file"] = destino.string();
            }

            frames.push_back(std::move(frame));
            ++idx;
        }
    }

    return {
        {"width", ancho},
        {"height", alto},
        {"cols", cols},
        {"rows", rows},
        {"cellWidth", cellW},
        {"cellHeight", cellH},
        {"margin", margin},
        {"spacing", spacing},
        {"totalCells", cols * rows},
        {"frameCount", static_cast<int>(frames.size())},
        {"frames", std::move(frames)},
    };
}

nlohmann::json validarTilesetJson(const fs::path& archivoTileset, std::string& error) {
    std::ifstream in(archivoTileset, std::ios::binary);
    if (!in.is_open()) {
        error = "no se pudo abrir el archivo tileset: " + archivoTileset.string();
        return nullptr;
    }
    const std::string contenido((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const auto j = nlohmann::json::parse(contenido, nullptr, false);
    if (j.is_discarded() || !j.is_object()) {
        error = "el archivo no es un objeto JSON valido";
        return nullptr;
    }

    nlohmann::json errores = nlohmann::json::array();
    nlohmann::json advertencias = nlohmann::json::array();

    const int tileW = j.contains("tilewidth") && j["tilewidth"].is_number_integer()
                          ? j["tilewidth"].get<int>()
                          : 0;
    const int tileH = j.contains("tileheight") && j["tileheight"].is_number_integer()
                          ? j["tileheight"].get<int>()
                          : 0;
    if (tileW <= 0) errores.push_back("tilewidth ausente o <= 0");
    if (tileH <= 0) errores.push_back("tileheight ausente o <= 0");

    const std::string imagenStr = j.contains("image") && j["image"].is_string()
                                      ? j["image"].get<std::string>()
                                      : std::string();
    if (imagenStr.empty()) errores.push_back("campo 'image' ausente o vacio");

    const int margin = std::max(0, j.value("margin", 0));
    const int spacing = std::max(0, j.value("spacing", 0));

    fs::path rutaImagen;
    int imgW = 0, imgH = 0, comp = 0;
    if (!imagenStr.empty()) {
        const fs::path rawImg(imagenStr);
        rutaImagen = rawImg.is_absolute() ? rawImg : (archivoTileset.parent_path() / rawImg);
        std::error_code ec;
        if (!fs::exists(rutaImagen, ec) || ec) {
            errores.push_back("imagen referenciada no existe: " + rutaImagen.string());
        } else {
            std::ifstream imgIn(rutaImagen, std::ios::binary);
            std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(imgIn)),
                                             std::istreambuf_iterator<char>());
            if (bytes.empty() ||
                !stbi_info_from_memory(bytes.data(), static_cast<int>(bytes.size()), &imgW, &imgH, &comp)) {
                errores.push_back("no se pudo leer dimensiones de la imagen: " + rutaImagen.string());
            }
        }
    }

    int expectedCols = 0;
    int expectedRows = 0;
    int expectedCount = 0;
    if (imgW > 0 && imgH > 0 && tileW > 0 && tileH > 0) {
        if (j.contains("imagewidth") && j["imagewidth"].is_number_integer() &&
            j["imagewidth"].get<int>() != imgW) {
            errores.push_back("imagewidth (" + std::to_string(j["imagewidth"].get<int>()) +
                              ") no coincide con el ancho real (" + std::to_string(imgW) + ")");
        }
        if (j.contains("imageheight") && j["imageheight"].is_number_integer() &&
            j["imageheight"].get<int>() != imgH) {
            errores.push_back("imageheight (" + std::to_string(j["imageheight"].get<int>()) +
                              ") no coincide con el alto real (" + std::to_string(imgH) + ")");
        }
        const int utilW = imgW - 2 * margin;
        const int utilH = imgH - 2 * margin;
        if (utilW < tileW || utilH < tileH) {
            errores.push_back("la imagen es mas pequena que un tile considerando margin");
        } else {
            expectedCols = (utilW + spacing) / (tileW + spacing);
            expectedRows = (utilH + spacing) / (tileH + spacing);
            expectedCount = expectedCols * expectedRows;

            const int sobranteW = utilW - (expectedCols * tileW + std::max(0, expectedCols - 1) * spacing);
            const int sobranteH = utilH - (expectedRows * tileH + std::max(0, expectedRows - 1) * spacing);
            if (sobranteW != 0 || sobranteH != 0) {
                advertencias.push_back("la imagen tiene pixeles sobrantes fuera de la grilla (" +
                                       std::to_string(sobranteW) + "x" + std::to_string(sobranteH) + ")");
            }
            if (j.contains("columns") && j["columns"].is_number_integer() &&
                j["columns"].get<int>() != expectedCols) {
                errores.push_back("columns (" + std::to_string(j["columns"].get<int>()) +
                                  ") no coincide con las columnas reales (" + std::to_string(expectedCols) + ")");
            }
            if (j.contains("tilecount") && j["tilecount"].is_number_integer() &&
                j["tilecount"].get<int>() != expectedCount) {
                advertencias.push_back("tilecount (" + std::to_string(j["tilecount"].get<int>()) +
                                       ") difiere del total calculado (" + std::to_string(expectedCount) + ")");
            }
        }
    }

    return {
        {"valid", errores.empty()},
        {"errors", std::move(errores)},
        {"warnings", std::move(advertencias)},
        {"tilewidth", tileW},
        {"tileheight", tileH},
        {"margin", margin},
        {"spacing", spacing},
        {"image", imagenStr},
        {"resolvedImage", rutaImagen.string()},
        {"imageWidth", imgW},
        {"imageHeight", imgH},
        {"expectedColumns", expectedCols},
        {"expectedRows", expectedRows},
        {"expectedTileCount", expectedCount},
    };
}

}  // namespace funshi::assets
