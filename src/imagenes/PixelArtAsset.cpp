/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
#include "funshi_assets/PixelArtAsset.h"
#include "funshi_assets/ImagenesAsset.h"

#include <stb_image/stb_image.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <limits>
#include <map>
#include <queue>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace funshi::assets {

namespace fs = std::filesystem;

namespace {

constexpr int kCanvasMaxLado = 512;
constexpr int kPaletaMaxColores = 256;

std::string aMinusculas(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

int hexVal(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

double luminancia(const ColorRgb8& c) {
    return 0.299 * static_cast<double>(c.r) + 0.587 * static_cast<double>(c.g) +
           0.114 * static_cast<double>(c.b);
}

double distanciaColor(const ColorRgb8& a, const ColorRgb8& b, MetricaColor metrica) {
    const double dr = static_cast<double>(a.r) - static_cast<double>(b.r);
    const double dg = static_cast<double>(a.g) - static_cast<double>(b.g);
    const double db = static_cast<double>(a.b) - static_cast<double>(b.b);
    if (metrica == MetricaColor::Rgb) {
        return dr * dr + dg * dg + db * db;
    }
    // Redmean perceptual approximation (rapida, determinista, sin dependencias externas).
    const double rMean = 0.5 * (static_cast<double>(a.r) + static_cast<double>(b.r));
    const double wr = 2.0 + rMean / 256.0;
    const double wg = 4.0;
    const double wb = 2.0 + (255.0 - rMean) / 256.0;
    return wr * dr * dr + wg * dg * dg + wb * db * db;
}

int indicePaletaMasCercano(const ColorRgb8& color, const std::vector<ColorRgb8>& paleta,
                           MetricaColor metrica) {
    if (paleta.empty()) return -1;
    int mejor = 0;
    double mejorDist = std::numeric_limits<double>::infinity();
    for (std::size_t i = 0; i < paleta.size(); ++i) {
        const double d = distanciaColor(color, paleta[i], metrica);
        if (d < mejorDist) {
            mejorDist = d;
            mejor = static_cast<int>(i);
            if (d == 0.0) break;
        }
    }
    return mejor;
}

// Hash entero determinista en [0, 1) para texturas procedurales de pixel art.
double hashRuido(int x, int y, int seed) {
    std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u +
                      static_cast<std::uint32_t>(y) * 668265263u +
                      static_cast<std::uint32_t>(seed) * 1274126177u;
    h = (h ^ (h >> 13u)) * 1274126177u;
    h ^= (h >> 16u);
    return static_cast<double>(h & 0x7fffffffu) / static_cast<double>(0x80000000u);
}

char simboloParaIndice(int idx) {
    if (idx < 0) return '.';
    if (idx < 10) return static_cast<char>('0' + idx);
    if (idx < 36) return static_cast<char>('A' + (idx - 10));
    if (idx < 62) return static_cast<char>('a' + (idx - 36));
    return '#';
}

bool validarIndiceColor(const CanvasPixelArt& canvas, int idx, std::string& error) {
    if (idx < -1 || idx >= static_cast<int>(canvas.paleta.size())) {
        error = "Indice de color fuera de rango: " + std::to_string(idx) +
                " (esperado -1.." + std::to_string(static_cast<int>(canvas.paleta.size()) - 1) + ")";
        return false;
    }
    return true;
}

std::vector<ColorRgb8> extraerPaletaMedianCut(const std::vector<ColorRgb8>& opacos, int maxColors) {
    if (opacos.empty()) return {ColorRgb8{0, 0, 0, 255}};
    const int limite = std::max(1, std::min(maxColors, kPaletaMaxColores));

    // Agrupar colores unicos primero para evitar trabajo redundante.
    std::unordered_map<std::uint32_t, std::size_t> frecuencias;
    frecuencias.reserve(opacos.size());
    for (const auto& c : opacos) {
        const std::uint32_t k = (static_cast<std::uint32_t>(c.r) << 16u) |
                                (static_cast<std::uint32_t>(c.g) << 8u) |
                                static_cast<std::uint32_t>(c.b);
        ++frecuencias[k];
    }

    struct EntradaColor {
        ColorRgb8 color;
        std::size_t cuenta;
    };
    std::vector<EntradaColor> unicos;
    unicos.reserve(frecuencias.size());
    for (const auto& kv : frecuencias) {
        ColorRgb8 c{
            static_cast<std::uint8_t>((kv.first >> 16u) & 0xffu),
            static_cast<std::uint8_t>((kv.first >> 8u) & 0xffu),
            static_cast<std::uint8_t>(kv.first & 0xffu),
            255,
        };
        unicos.push_back({c, kv.second});
    }

    // Orden estable por RGB antes de particionar para determinismo total entre plataformas.
    std::sort(unicos.begin(), unicos.end(), [](const EntradaColor& a, const EntradaColor& b) {
        if (a.color.r != b.color.r) return a.color.r < b.color.r;
        if (a.color.g != b.color.g) return a.color.g < b.color.g;
        return a.color.b < b.color.b;
    });

    if (static_cast<int>(unicos.size()) <= limite) {
        std::vector<ColorRgb8> out;
        out.reserve(unicos.size());
        for (const auto& e : unicos) out.push_back(e.color);
        std::sort(out.begin(), out.end(), [](const ColorRgb8& a, const ColorRgb8& b) {
            const double la = luminancia(a), lb = luminancia(b);
            if (la != lb) return la < lb;
            return (a.r * 65536 + a.g * 256 + a.b) < (b.r * 65536 + b.g * 256 + b.b);
        });
        return out;
    }

    struct Caja {
        std::vector<EntradaColor> items;
        int rangoMax() const {
            if (items.size() <= 1) return 0;
            int minR = 255, maxR = 0, minG = 255, maxG = 0, minB = 255, maxB = 0;
            for (const auto& e : items) {
                minR = std::min<int>(minR, e.color.r); maxR = std::max<int>(maxR, e.color.r);
                minG = std::min<int>(minG, e.color.g); maxG = std::max<int>(maxG, e.color.g);
                minB = std::min<int>(minB, e.color.b); maxB = std::max<int>(maxB, e.color.b);
            }
            return std::max({maxR - minR, maxG - minG, maxB - minB});
        }
        int canalDominante() const {
            int minR = 255, maxR = 0, minG = 255, maxG = 0, minB = 255, maxB = 0;
            for (const auto& e : items) {
                minR = std::min<int>(minR, e.color.r); maxR = std::max<int>(maxR, e.color.r);
                minG = std::min<int>(minG, e.color.g); maxG = std::max<int>(maxG, e.color.g);
                minB = std::min<int>(minB, e.color.b); maxB = std::max<int>(maxB, e.color.b);
            }
            const int dR = maxR - minR, dG = maxG - minG, dB = maxB - minB;
            if (dG >= dR && dG >= dB) return 1;
            if (dR >= dG && dR >= dB) return 0;
            return 2;
        }
        std::size_t pesoTotal() const {
            std::size_t sum = 0;
            for (const auto& e : items) sum += e.cuenta;
            return sum;
        }
    };

    std::vector<Caja> cajas;
    cajas.push_back(Caja{std::move(unicos)});

    while (static_cast<int>(cajas.size()) < limite) {
        std::size_t idxMejor = cajas.size();
        int mejorScore = 0;
        for (std::size_t i = 0; i < cajas.size(); ++i) {
            if (cajas[i].items.size() < 2) continue;
            const int rango = cajas[i].rangoMax();
            if (rango > mejorScore) {
                mejorScore = rango;
                idxMejor = i;
            }
        }
        if (idxMejor == cajas.size() || mejorScore == 0) break;

        Caja caja = std::move(cajas[idxMejor]);
        cajas.erase(cajas.begin() + static_cast<std::ptrdiff_t>(idxMejor));

        const int canal = caja.canalDominante();
        std::sort(caja.items.begin(), caja.items.end(), [canal](const EntradaColor& a, const EntradaColor& b) {
            const int va = canal == 0 ? a.color.r : (canal == 1 ? a.color.g : a.color.b);
            const int vb = canal == 0 ? b.color.r : (canal == 1 ? b.color.g : b.color.b);
            if (va != vb) return va < vb;
            return (a.color.r * 65536 + a.color.g * 256 + a.color.b) <
                   (b.color.r * 65536 + b.color.g * 256 + b.color.b);
        });

        const std::size_t mitadPeso = caja.pesoTotal() / 2;
        std::size_t acc = 0;
        std::size_t corte = 1;
        for (std::size_t i = 0; i + 1 < caja.items.size(); ++i) {
            acc += caja.items[i].cuenta;
            corte = i + 1;
            if (acc >= mitadPeso) break;
        }

        Caja izq, der;
        izq.items.assign(caja.items.begin(), caja.items.begin() + static_cast<std::ptrdiff_t>(corte));
        der.items.assign(caja.items.begin() + static_cast<std::ptrdiff_t>(corte), caja.items.end());
        cajas.push_back(std::move(izq));
        cajas.push_back(std::move(der));
    }

    std::vector<ColorRgb8> paleta;
    paleta.reserve(cajas.size());
    for (const auto& c : cajas) {
        double sr = 0.0, sg = 0.0, sb = 0.0, sw = 0.0;
        for (const auto& e : c.items) {
            const double w = static_cast<double>(e.cuenta);
            sr += static_cast<double>(e.color.r) * w;
            sg += static_cast<double>(e.color.g) * w;
            sb += static_cast<double>(e.color.b) * w;
            sw += w;
        }
        if (sw <= 0.0) continue;
        paleta.push_back(ColorRgb8{
            static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(std::lround(sr / sw)), 0, 255)),
            static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(std::lround(sg / sw)), 0, 255)),
            static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(std::lround(sb / sw)), 0, 255)),
            255,
        });
    }

    std::sort(paleta.begin(), paleta.end(), [](const ColorRgb8& a, const ColorRgb8& b) {
        const double la = luminancia(a), lb = luminancia(b);
        if (la != lb) return la < lb;
        return (a.r * 65536 + a.g * 256 + a.b) < (b.r * 65536 + b.g * 256 + b.b);
    });
    return paleta;
}

bool cargarPngRgba(const fs::path& ruta, int& ancho, int& alto, std::vector<std::uint8_t>& rgba,
                   std::string& error) {
    int canales = 0;
    unsigned char* raw = stbi_load(ruta.string().c_str(), &ancho, &alto, &canales, 4);
    if (!raw || ancho <= 0 || alto <= 0) {
        if (raw) stbi_image_free(raw);
        error = "No se pudo leer la imagen " + ruta.string();
        return false;
    }
    rgba.assign(raw, raw + static_cast<std::size_t>(ancho) * static_cast<std::size_t>(alto) * 4u);
    stbi_image_free(raw);
    return true;
}

bool parsearPaletaDesdeJson(const nlohmann::json& j, std::vector<ColorRgb8>& paleta, std::string& error) {
    paleta.clear();
    if (!j.is_array() || j.empty()) {
        error = "La paleta debe ser un arreglo JSON no vacio";
        return false;
    }
    if (static_cast<int>(j.size()) > kPaletaMaxColores) {
        error = "La paleta supera el maximo de " + std::to_string(kPaletaMaxColores) + " colores";
        return false;
    }
    paleta.reserve(j.size());
    for (const auto& item : j) {
        ColorRgb8 c;
        if (item.is_string()) {
            const std::string txt = item.get<std::string>();
            if (!parsearColorHex(txt, c)) {
                ColorRgba cf;
                if (!colorDesdeJson(item, cf)) {
                    error = "Color de paleta invalido: " + txt;
                    return false;
                }
                c.r = static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(std::lround(cf.r * 255.0f)), 0, 255));
                c.g = static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(std::lround(cf.g * 255.0f)), 0, 255));
                c.b = static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(std::lround(cf.b * 255.0f)), 0, 255));
                c.a = static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(std::lround(cf.a * 255.0f)), 0, 255));
            }
        } else {
            ColorRgba cf;
            if (!colorDesdeJson(item, cf)) {
                error = "Entrada de paleta invalida";
                return false;
            }
            c.r = static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(std::lround(cf.r * 255.0f)), 0, 255));
            c.g = static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(std::lround(cf.g * 255.0f)), 0, 255));
            c.b = static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(std::lround(cf.b * 255.0f)), 0, 255));
            c.a = static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(std::lround(cf.a * 255.0f)), 0, 255));
        }
        paleta.push_back(c);
    }
    return true;
}

std::vector<std::uint8_t> escalarNearestPreview(const CanvasPixelArt& canvas, int targetMaxSide,
                                                bool dibujarGrilla, int& outW, int& outH) {
    const int maxDim = std::max(canvas.ancho, canvas.alto);
    const int scale = std::max(1, targetMaxSide / std::max(1, maxDim));
    outW = canvas.ancho * scale;
    outH = canvas.alto * scale;
    std::vector<std::uint8_t> rgba(static_cast<std::size_t>(outW) * static_cast<std::size_t>(outH) * 4u, 0u);

    for (int y = 0; y < canvas.alto; ++y) {
        for (int x = 0; x < canvas.ancho; ++x) {
            const int idx = canvas.obtenerPixel(x, y);
            const bool opaco = idx >= 0 && idx < static_cast<int>(canvas.paleta.size());
            ColorRgb8 col = opaco ? canvas.paleta[static_cast<std::size_t>(idx)] : ColorRgb8{0, 0, 0, 0};

            for (int dy = 0; dy < scale; ++dy) {
                for (int dx = 0; dx < scale; ++dx) {
                    const int px = x * scale + dx;
                    const int py = y * scale + dy;
                    auto* dst = &rgba[(static_cast<std::size_t>(py) * static_cast<std::size_t>(outW) +
                                       static_cast<std::size_t>(px)) * 4u];
                    if (dibujarGrilla && scale >= 6 && (dx == 0 || dy == 0)) {
                        if (opaco) {
                            dst[0] = static_cast<std::uint8_t>(col.r / 2 + 24);
                            dst[1] = static_cast<std::uint8_t>(col.g / 2 + 24);
                            dst[2] = static_cast<std::uint8_t>(col.b / 2 + 24);
                            dst[3] = 255;
                        } else {
                            dst[0] = 64; dst[1] = 64; dst[2] = 64; dst[3] = 160;
                        }
                    } else if (opaco) {
                        dst[0] = col.r; dst[1] = col.g; dst[2] = col.b; dst[3] = col.a;
                    } else {
                        // Ajedrez sutil para transparencia en vista previa cuando se pide grilla.
                        if (dibujarGrilla) {
                            const bool par = ((x + y) % 2) == 0;
                            const std::uint8_t v = par ? 36 : 48;
                            dst[0] = v; dst[1] = v; dst[2] = v; dst[3] = 255;
                        }
                    }
                }
            }
        }
    }
    return rgba;
}

int buscarIndiceMasOscuro(const std::vector<ColorRgb8>& paleta, int actual, double factor) {
    if (paleta.empty() || actual < 0 || actual >= static_cast<int>(paleta.size())) return actual;
    const ColorRgb8& orig = paleta[static_cast<std::size_t>(actual)];
    ColorRgb8 objetivo{
        static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(std::lround(orig.r * factor)), 0, 255)),
        static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(std::lround(orig.g * factor)), 0, 255)),
        static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(std::lround(orig.b * factor)), 0, 255)),
        orig.a,
    };
    return indicePaletaMasCercano(objetivo, paleta, MetricaColor::Redmean);
}

int buscarIndiceMasClaro(const std::vector<ColorRgb8>& paleta, int actual, double boost) {
    if (paleta.empty() || actual < 0 || actual >= static_cast<int>(paleta.size())) return actual;
    const ColorRgb8& orig = paleta[static_cast<std::size_t>(actual)];
    ColorRgb8 objetivo{
        static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(std::lround(orig.r + (255 - orig.r) * boost)), 0, 255)),
        static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(std::lround(orig.g + (255 - orig.g) * boost)), 0, 255)),
        static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(std::lround(orig.b + (255 - orig.b) * boost)), 0, 255)),
        orig.a,
    };
    return indicePaletaMasCercano(objetivo, paleta, MetricaColor::Redmean);
}

// Genera una variante autotile para la mascara de 4 bits (N=1, E=2, S=4, O=8) conservando
// estrictamente los colores de la paleta del tile base.
CanvasPixelArt construirVarianteAutotile(const CanvasPixelArt& base, int mascara, bool esquinasRedondeadas) {
    CanvasPixelArt out = base;
    const bool conectadoN = (mascara & 1) != 0;
    const bool conectadoE = (mascara & 2) != 0;
    const bool conectadoS = (mascara & 4) != 0;
    const bool conectadoO = (mascara & 8) != 0;

    const int w = base.ancho;
    const int h = base.alto;
    const int grosorBorde = std::max(1, std::min(w, h) / 16);

    // Borde expuesto superior: luz suave + linea de contorno.
    if (!conectadoN) {
        for (int x = 0; x < w; ++x) {
            for (int t = 0; t < grosorBorde && t < h; ++t) {
                const int c = out.obtenerPixel(x, t);
                if (c >= 0) out.asignarPixel(x, t, buscarIndiceMasOscuro(base.paleta, c, 0.55));
            }
            if (grosorBorde < h) {
                const int c2 = out.obtenerPixel(x, grosorBorde);
                if (c2 >= 0) out.asignarPixel(x, grosorBorde, buscarIndiceMasClaro(base.paleta, c2, 0.25));
            }
        }
    }
    // Borde expuesto inferior: sombra marcada.
    if (!conectadoS) {
        for (int x = 0; x < w; ++x) {
            for (int t = 0; t < grosorBorde && t < h; ++t) {
                const int y = h - 1 - t;
                const int c = out.obtenerPixel(x, y);
                if (c >= 0) out.asignarPixel(x, y, buscarIndiceMasOscuro(base.paleta, c, 0.45));
            }
            if (h - 1 - grosorBorde >= 0) {
                const int c2 = out.obtenerPixel(x, h - 1 - grosorBorde);
                if (c2 >= 0) out.asignarPixel(x, h - 1 - grosorBorde, buscarIndiceMasOscuro(base.paleta, c2, 0.75));
            }
        }
    }
    // Borde expuesto izquierdo.
    if (!conectadoO) {
        for (int y = 0; y < h; ++y) {
            for (int t = 0; t < grosorBorde && t < w; ++t) {
                const int c = out.obtenerPixel(t, y);
                if (c >= 0) out.asignarPixel(t, y, buscarIndiceMasOscuro(base.paleta, c, 0.55));
            }
        }
    }
    // Borde expuesto derecho.
    if (!conectadoE) {
        for (int y = 0; y < h; ++y) {
            for (int t = 0; t < grosorBorde && t < w; ++t) {
                const int x = w - 1 - t;
                const int c = out.obtenerPixel(x, y);
                if (c >= 0) out.asignarPixel(x, y, buscarIndiceMasOscuro(base.paleta, c, 0.50));
            }
        }
    }

    // Esquinas exteriores redondeadas de 1 px cuando dos bordes adyacentes estan expuestos.
    if (esquinasRedondeadas && w >= 6 && h >= 6) {
        if (!conectadoN && !conectadoO) out.asignarPixel(0, 0, -1);
        if (!conectadoN && !conectadoE) out.asignarPixel(w - 1, 0, -1);
        if (!conectadoS && !conectadoO) out.asignarPixel(0, h - 1, -1);
        if (!conectadoS && !conectadoE) out.asignarPixel(w - 1, h - 1, -1);
    }
    return out;
}

}  // namespace

void CanvasPixelArt::inicializar(int w, int h, const std::vector<ColorRgb8>& pal, int valorInicial) {
    ancho = std::max(1, w);
    alto = std::max(1, h);
    paleta = pal;
    pixeles.assign(static_cast<std::size_t>(ancho) * static_cast<std::size_t>(alto), valorInicial);
}

int CanvasPixelArt::obtenerPixel(int x, int y) const {
    if (x < 0 || x >= ancho || y < 0 || y >= alto) return -1;
    const std::size_t idx = static_cast<std::size_t>(y) * static_cast<std::size_t>(ancho) +
                            static_cast<std::size_t>(x);
    if (idx >= pixeles.size()) return -1;
    return pixeles[idx];
}

bool CanvasPixelArt::asignarPixel(int x, int y, int indiceColor) {
    if (x < 0 || x >= ancho || y < 0 || y >= alto) return false;
    if (indiceColor < -1 || indiceColor >= static_cast<int>(paleta.size())) return false;
    pixeles[static_cast<std::size_t>(y) * static_cast<std::size_t>(ancho) +
            static_cast<std::size_t>(x)] = indiceColor;
    return true;
}

std::vector<std::uint8_t> CanvasPixelArt::aRgba8() const {
    std::vector<std::uint8_t> out(static_cast<std::size_t>(ancho) * static_cast<std::size_t>(alto) * 4u, 0u);
    for (int y = 0; y < alto; ++y) {
        for (int x = 0; x < ancho; ++x) {
            const int idx = obtenerPixel(x, y);
            if (idx >= 0 && idx < static_cast<int>(paleta.size())) {
                const auto& c = paleta[static_cast<std::size_t>(idx)];
                auto* dst = &out[(static_cast<std::size_t>(y) * static_cast<std::size_t>(ancho) +
                                  static_cast<std::size_t>(x)) * 4u];
                dst[0] = c.r;
                dst[1] = c.g;
                dst[2] = c.b;
                dst[3] = c.a;
            }
        }
    }
    return out;
}

std::vector<std::string> CanvasPixelArt::aGrillaAscii() const {
    std::vector<std::string> filas;
    filas.reserve(static_cast<std::size_t>(alto));
    for (int y = 0; y < alto; ++y) {
        std::string fila;
        fila.reserve(static_cast<std::size_t>(ancho));
        for (int x = 0; x < ancho; ++x) {
            fila.push_back(simboloParaIndice(obtenerPixel(x, y)));
        }
        filas.push_back(std::move(fila));
    }
    return filas;
}

nlohmann::json CanvasPixelArt::aJsonPixelData() const {
    nlohmann::json filas = nlohmann::json::array();
    for (int y = 0; y < alto; ++y) {
        nlohmann::json fila = nlohmann::json::array();
        for (int x = 0; x < ancho; ++x) {
            fila.push_back(obtenerPixel(x, y));
        }
        filas.push_back(std::move(fila));
    }
    return filas;
}

bool parsearColorHex(const std::string& texto, ColorRgb8& salida) {
    std::string h = texto;
    if (!h.empty() && h[0] == '#') h.erase(h.begin());
    if (h.size() == 3) {
        const int r = hexVal(h[0]), g = hexVal(h[1]), b = hexVal(h[2]);
        if (r < 0 || g < 0 || b < 0) return false;
        salida = ColorRgb8{
            static_cast<std::uint8_t>(r * 17),
            static_cast<std::uint8_t>(g * 17),
            static_cast<std::uint8_t>(b * 17),
            255,
        };
        return true;
    }
    if (h.size() == 6 || h.size() == 8) {
        int vals[8] = {0};
        for (std::size_t i = 0; i < h.size(); ++i) {
            vals[i] = hexVal(h[i]);
            if (vals[i] < 0) return false;
        }
        salida.r = static_cast<std::uint8_t>(vals[0] * 16 + vals[1]);
        salida.g = static_cast<std::uint8_t>(vals[2] * 16 + vals[3]);
        salida.b = static_cast<std::uint8_t>(vals[4] * 16 + vals[5]);
        salida.a = (h.size() == 8) ? static_cast<std::uint8_t>(vals[6] * 16 + vals[7]) : 255;
        return true;
    }
    return false;
}

std::string colorAHex(const ColorRgb8& color) {
    char buf[16];
    if (color.a == 255) {
        std::snprintf(buf, sizeof(buf), "#%02x%02x%02x", color.r, color.g, color.b);
    } else {
        std::snprintf(buf, sizeof(buf), "#%02x%02x%02x%02x", color.r, color.g, color.b, color.a);
    }
    return std::string(buf);
}

std::vector<std::string> nombresPresetsPaleta() {
    return {"pico8", "endesga16", "gb4", "dungeon16", "terreno16"};
}

bool paletaPreset(const std::string& nombre, std::vector<std::string>& coloresHex) {
    const std::string n = aMinusculas(nombre);
    if (n == "pico8") {
        coloresHex = {
            "#000000", "#1d2b53", "#7e2553", "#008751",
            "#ab5236", "#5f574f", "#c2c3c7", "#fff1e8",
            "#ff004d", "#ffa300", "#ffec27", "#00e436",
            "#29adff", "#83769c", "#ff77a8", "#ffccaa",
        };
        return true;
    }
    if (n == "endesga16") {
        coloresHex = {
            "#181425", "#262b44", "#3a4466", "#5a6988",
            "#8b9bb4", "#c0cbdc", "#ffffff", "#e43b44",
            "#f77622", "#feae34", "#fee761", "#63c74d",
            "#3e8948", "#0095e9", "#124e89", "#b55088",
        };
        return true;
    }
    if (n == "gb4") {
        coloresHex = {"#0f380f", "#306230", "#8bac0f", "#9bbc0f"};
        return true;
    }
    if (n == "dungeon16") {
        coloresHex = {
            "#141013", "#241d26", "#3b3242", "#595266",
            "#7d778a", "#a9a6b5", "#dedce6", "#3d2219",
            "#6b3d28", "#9c623c", "#cf945b", "#2d4c2b",
            "#4f7a38", "#8cb54e", "#a83232", "#e88a36",
        };
        return true;
    }
    if (n == "terreno16") {
        coloresHex = {
            "#1f1b18", "#3b2e25", "#5c4635", "#826449",
            "#a88765", "#cfb28c", "#244729", "#3c6e35",
            "#609944", "#8ec458", "#3e4752", "#636e7a",
            "#8f9ba6", "#c2ccd4", "#2b5b84", "#4d8fc2",
        };
        return true;
    }
    return false;
}

bool aplicarOperacionesPixelArt(CanvasPixelArt& canvas, const nlohmann::json& ops,
                                int& operacionesAplicadas, std::string& error) {
    operacionesAplicadas = 0;
    error.clear();
    if (!ops.is_array()) {
        error = "El campo 'ops' debe ser un arreglo JSON";
        return false;
    }

    auto leerListaColores = [&](const nlohmann::json& item, std::vector<int>& out) -> bool {
        out.clear();
        if (!item.contains("colors") || !item["colors"].is_array() || item["colors"].empty()) {
            error = "La operacion requiere un arreglo no vacio 'colors'";
            return false;
        }
        for (const auto& v : item["colors"]) {
            if (!v.is_number_integer()) {
                error = "Cada elemento de 'colors' debe ser un indice entero";
                return false;
            }
            const int c = v.get<int>();
            if (!validarIndiceColor(canvas, c, error)) return false;
            out.push_back(c);
        }
        return true;
    };

    for (std::size_t idxOp = 0; idxOp < ops.size(); ++idxOp) {
        const auto& op = ops[idxOp];
        if (!op.is_object() || !op.contains("op") || !op["op"].is_string()) {
            error = "Operacion #" + std::to_string(idxOp) + " sin campo string 'op'";
            return false;
        }
        const std::string tipo = aMinusculas(op["op"].get<std::string>());

        if (tipo == "pixel" || tipo == "draw_pixel") {
            const int x = op.value("x", -1);
            const int y = op.value("y", -1);
            const int color = op.value("color", -2);
            if (!validarIndiceColor(canvas, color, error)) return false;
            canvas.asignarPixel(x, y, color);
        } else if (tipo == "pixels" || tipo == "draw_pixels") {
            if (!op.contains("points") && !op.contains("pixels")) {
                error = "Operacion 'pixels' requiere arreglo 'points' o 'pixels'";
                return false;
            }
            const auto& arr = op.contains("points") ? op["points"] : op["pixels"];
            if (!arr.is_array()) {
                error = "Operacion 'pixels': 'points' debe ser un arreglo";
                return false;
            }
            for (const auto& pt : arr) {
                if (!pt.is_object()) continue;
                const int color = pt.value("color", op.value("color", -1));
                if (!validarIndiceColor(canvas, color, error)) return false;
                canvas.asignarPixel(pt.value("x", -1), pt.value("y", -1), color);
            }
        } else if (tipo == "fill_rect") {
            int x1 = op.value("x1", op.value("x", 0));
            int y1 = op.value("y1", op.value("y", 0));
            int x2 = op.contains("x2") ? op["x2"].get<int>() : (x1 + op.value("w", 1) - 1);
            int y2 = op.contains("y2") ? op["y2"].get<int>() : (y1 + op.value("h", 1) - 1);
            if (x1 > x2) std::swap(x1, x2);
            if (y1 > y2) std::swap(y1, y2);
            const int color = op.value("color", -2);
            if (!validarIndiceColor(canvas, color, error)) return false;
            for (int y = std::max(0, y1); y <= std::min(canvas.alto - 1, y2); ++y) {
                for (int x = std::max(0, x1); x <= std::min(canvas.ancho - 1, x2); ++x) {
                    canvas.asignarPixel(x, y, color);
                }
            }
        } else if (tipo == "fill_row") {
            const int y = op.value("y", 0);
            int x1 = op.value("xStart", op.value("x1", 0));
            int x2 = op.value("xEnd", op.value("x2", canvas.ancho - 1));
            if (x1 > x2) std::swap(x1, x2);
            const int color = op.value("color", -2);
            if (!validarIndiceColor(canvas, color, error)) return false;
            for (int x = std::max(0, x1); x <= std::min(canvas.ancho - 1, x2); ++x) {
                canvas.asignarPixel(x, y, color);
            }
        } else if (tipo == "fill_column") {
            const int x = op.value("x", 0);
            int y1 = op.value("yStart", op.value("y1", 0));
            int y2 = op.value("yEnd", op.value("y2", canvas.alto - 1));
            if (y1 > y2) std::swap(y1, y2);
            const int color = op.value("color", -2);
            if (!validarIndiceColor(canvas, color, error)) return false;
            for (int y = std::max(0, y1); y <= std::min(canvas.alto - 1, y2); ++y) {
                canvas.asignarPixel(x, y, color);
            }
        } else if (tipo == "line" || tipo == "draw_line") {
            int x1 = op.value("x1", 0), y1 = op.value("y1", 0);
            const int x2 = op.value("x2", 0), y2 = op.value("y2", 0);
            const int color = op.value("color", -2);
            if (!validarIndiceColor(canvas, color, error)) return false;
            const int dx = std::abs(x2 - x1), dy = std::abs(y2 - y1);
            const int sx = x1 < x2 ? 1 : -1;
            const int sy = y1 < y2 ? 1 : -1;
            int err = dx - dy;
            while (true) {
                canvas.asignarPixel(x1, y1, color);
                if (x1 == x2 && y1 == y2) break;
                const int e2 = 2 * err;
                if (e2 > -dy) { err -= dy; x1 += sx; }
                if (e2 < dx) { err += dx; y1 += sy; }
            }
        } else if (tipo == "circle" || tipo == "draw_circle") {
            const int cx = op.value("cx", 0), cy = op.value("cy", 0);
            const int r = std::max(0, op.value("radius", op.value("r", 1)));
            const bool fill = op.value("fill", true);
            const int color = op.value("color", -2);
            if (!validarIndiceColor(canvas, color, error)) return false;
            const int r2 = r * r;
            for (int y = std::max(0, cy - r); y <= std::min(canvas.alto - 1, cy + r); ++y) {
                for (int x = std::max(0, cx - r); x <= std::min(canvas.ancho - 1, cx + r); ++x) {
                    const int dx = x - cx, dy = y - cy;
                    const int d2 = dx * dx + dy * dy;
                    if (fill) {
                        if (d2 <= r2) canvas.asignarPixel(x, y, color);
                    } else {
                        if (std::abs(d2 - r2) <= std::max(1, r)) canvas.asignarPixel(x, y, color);
                    }
                }
            }
        } else if (tipo == "ellipse" || tipo == "draw_ellipse") {
            const int cx = op.value("cx", 0), cy = op.value("cy", 0);
            const int rx = std::max(1, op.value("rx", 1));
            const int ry = std::max(1, op.value("ry", 1));
            const bool fill = op.value("fill", true);
            const int color = op.value("color", -2);
            if (!validarIndiceColor(canvas, color, error)) return false;
            for (int y = std::max(0, cy - ry); y <= std::min(canvas.alto - 1, cy + ry); ++y) {
                for (int x = std::max(0, cx - rx); x <= std::min(canvas.ancho - 1, cx + rx); ++x) {
                    const double nx = static_cast<double>(x - cx) / static_cast<double>(rx);
                    const double ny = static_cast<double>(y - cy) / static_cast<double>(ry);
                    const double d = nx * nx + ny * ny;
                    if (fill) {
                        if (d <= 1.0) canvas.asignarPixel(x, y, color);
                    } else {
                        if (std::fabs(d - 1.0) <= 0.28) canvas.asignarPixel(x, y, color);
                    }
                }
            }
        } else if (tipo == "triangle" || tipo == "draw_triangle") {
            const int x1 = op.value("x1", 0), y1 = op.value("y1", 0);
            const int x2 = op.value("x2", 0), y2 = op.value("y2", 0);
            const int x3 = op.value("x3", 0), y3 = op.value("y3", 0);
            const int color = op.value("color", -2);
            if (!validarIndiceColor(canvas, color, error)) return false;
            auto signo = [](int px, int py, int ax, int ay, int bx, int by) {
                return (px - bx) * (ay - by) - (ax - bx) * (py - by);
            };
            const int minX = std::max(0, std::min({x1, x2, x3}));
            const int maxX = std::min(canvas.ancho - 1, std::max({x1, x2, x3}));
            const int minY = std::max(0, std::min({y1, y2, y3}));
            const int maxY = std::min(canvas.alto - 1, std::max({y1, y2, y3}));
            for (int y = minY; y <= maxY; ++y) {
                for (int x = minX; x <= maxX; ++x) {
                    const int d1 = signo(x, y, x1, y1, x2, y2);
                    const int d2 = signo(x, y, x2, y2, x3, y3);
                    const int d3 = signo(x, y, x3, y3, x1, y1);
                    const bool neg = (d1 < 0) || (d2 < 0) || (d3 < 0);
                    const bool pos = (d1 > 0) || (d2 > 0) || (d3 > 0);
                    if (!(neg && pos)) canvas.asignarPixel(x, y, color);
                }
            }
        } else if (tipo == "rotated_rect" || tipo == "draw_rotated_rect") {
            const double cx = op.value("cx", 0.0), cy = op.value("cy", 0.0);
            const double w = std::max(1.0, op.value("w", op.value("width", 2.0)));
            const double h = std::max(1.0, op.value("h", op.value("height", 2.0)));
            const double deg = op.value("angle", 0.0);
            const int color = op.value("color", -2);
            if (!validarIndiceColor(canvas, color, error)) return false;
            const double rad = -deg * 3.14159265358979323846 / 180.0;
            const double cs = std::cos(rad), sn = std::sin(rad);
            const double halfW = w * 0.5, halfH = h * 0.5;
            const int bound = static_cast<int>(std::ceil(std::hypot(halfW, halfH))) + 1;
            const int minX = std::max(0, static_cast<int>(std::floor(cx)) - bound);
            const int maxX = std::min(canvas.ancho - 1, static_cast<int>(std::ceil(cx)) + bound);
            const int minY = std::max(0, static_cast<int>(std::floor(cy)) - bound);
            const int maxY = std::min(canvas.alto - 1, static_cast<int>(std::ceil(cy)) + bound);
            for (int y = minY; y <= maxY; ++y) {
                for (int x = minX; x <= maxX; ++x) {
                    const double dx = static_cast<double>(x) - cx;
                    const double dy = static_cast<double>(y) - cy;
                    const double lx = dx * cs - dy * sn;
                    const double ly = dx * sn + dy * cs;
                    if (std::fabs(lx) <= halfW && std::fabs(ly) <= halfH) {
                        canvas.asignarPixel(x, y, color);
                    }
                }
            }
        } else if (tipo == "flood_fill") {
            const int sx = op.value("x", -1), sy = op.value("y", -1);
            const int color = op.value("color", -2);
            if (!validarIndiceColor(canvas, color, error)) return false;
            if (sx >= 0 && sx < canvas.ancho && sy >= 0 && sy < canvas.alto) {
                const int objetivo = canvas.obtenerPixel(sx, sy);
                if (objetivo != color) {
                    std::queue<std::pair<int, int>> cola;
                    cola.push({sx, sy});
                    canvas.asignarPixel(sx, sy, color);
                    static constexpr int kDirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                    while (!cola.empty()) {
                        const auto [px, py] = cola.front();
                        cola.pop();
                        for (const auto& d : kDirs) {
                            const int nx = px + d[0], ny = py + d[1];
                            if (nx >= 0 && nx < canvas.ancho && ny >= 0 && ny < canvas.alto &&
                                canvas.obtenerPixel(nx, ny) == objetivo) {
                                canvas.asignarPixel(nx, ny, color);
                                cola.push({nx, ny});
                            }
                        }
                    }
                }
            }
        } else if (tipo == "noise_rect" || tipo == "noise_fill_rect") {
            int x1 = op.value("x1", 0), y1 = op.value("y1", 0);
            int x2 = op.value("x2", canvas.ancho - 1), y2 = op.value("y2", canvas.alto - 1);
            if (x1 > x2) std::swap(x1, x2);
            if (y1 > y2) std::swap(y1, y2);
            std::vector<int> colores;
            if (!leerListaColores(op, colores)) return false;
            const int seed = op.value("seed", 42);
            const double scale = std::max(0.05, op.value("scale", 1.0));
            for (int y = std::max(0, y1); y <= std::min(canvas.alto - 1, y2); ++y) {
                for (int x = std::max(0, x1); x <= std::min(canvas.ancho - 1, x2); ++x) {
                    const double n = hashRuido(static_cast<int>(std::floor(x * scale)),
                                               static_cast<int>(std::floor(y * scale)), seed);
                    const std::size_t ci = static_cast<std::size_t>(n * static_cast<double>(colores.size())) %
                                           colores.size();
                    canvas.asignarPixel(x, y, colores[ci]);
                }
            }
        } else if (tipo == "noise_circle" || tipo == "noise_fill_circle") {
            const int cx = op.value("cx", 0), cy = op.value("cy", 0);
            const int r = std::max(0, op.value("radius", op.value("r", 1)));
            std::vector<int> colores;
            if (!leerListaColores(op, colores)) return false;
            const int seed = op.value("seed", 42);
            const int r2 = r * r;
            for (int y = std::max(0, cy - r); y <= std::min(canvas.alto - 1, cy + r); ++y) {
                for (int x = std::max(0, cx - r); x <= std::min(canvas.ancho - 1, cx + r); ++x) {
                    const int dx = x - cx, dy = y - cy;
                    if (dx * dx + dy * dy <= r2) {
                        const double n = hashRuido(x, y, seed);
                        const std::size_t ci = static_cast<std::size_t>(n * static_cast<double>(colores.size())) %
                                               colores.size();
                        canvas.asignarPixel(x, y, colores[ci]);
                    }
                }
            }
        } else if (tipo == "voronoi" || tipo == "voronoi_fill") {
            int x1 = op.value("x1", 0), y1 = op.value("y1", 0);
            int x2 = op.value("x2", canvas.ancho - 1), y2 = op.value("y2", canvas.alto - 1);
            if (x1 > x2) std::swap(x1, x2);
            if (y1 > y2) std::swap(y1, y2);
            std::vector<int> colores;
            if (!leerListaColores(op, colores)) return false;
            const int numPoints = std::max(1, std::min(256, op.value("numPoints", op.value("num_points", 8))));
            const int seed = op.value("seed", 42);
            const int w = std::max(1, x2 - x1 + 1);
            const int h = std::max(1, y2 - y1 + 1);
            struct PuntoV { int x, y, color; };
            std::vector<PuntoV> pts;
            pts.reserve(static_cast<std::size_t>(numPoints));
            for (int i = 0; i < numPoints; ++i) {
                const int px = x1 + static_cast<int>(hashRuido(i, 0, seed) * w);
                const int py = y1 + static_cast<int>(hashRuido(0, i, seed + 97) * h);
                pts.push_back({px, py, colores[static_cast<std::size_t>(i) % colores.size()]});
            }
            for (int y = std::max(0, y1); y <= std::min(canvas.alto - 1, y2); ++y) {
                for (int x = std::max(0, x1); x <= std::min(canvas.ancho - 1, x2); ++x) {
                    int mejorDist = std::numeric_limits<int>::max();
                    int mejorColor = colores[0];
                    for (const auto& p : pts) {
                        const int d = (x - p.x) * (x - p.x) + (y - p.y) * (y - p.y);
                        if (d < mejorDist) {
                            mejorDist = d;
                            mejorColor = p.color;
                        }
                    }
                    canvas.asignarPixel(x, y, mejorColor);
                }
            }
        } else if (tipo == "outline") {
            const int color = op.value("color", 0);
            if (!validarIndiceColor(canvas, color, error)) return false;
            const bool incluirDiagonales = op.value("diagonals", false);
            std::vector<std::pair<int, int>> bordes;
            static constexpr int kDirs4[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            static constexpr int kDirs8[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1},
                                                 {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
            for (int y = 0; y < canvas.alto; ++y) {
                for (int x = 0; x < canvas.ancho; ++x) {
                    if (canvas.obtenerPixel(x, y) != -1) continue;
                    bool toca = false;
                    if (incluirDiagonales) {
                        for (const auto& d : kDirs8) {
                            if (canvas.obtenerPixel(x + d[0], y + d[1]) >= 0) { toca = true; break; }
                        }
                    } else {
                        for (const auto& d : kDirs4) {
                            if (canvas.obtenerPixel(x + d[0], y + d[1]) >= 0) { toca = true; break; }
                        }
                    }
                    if (toca) bordes.push_back({x, y});
                }
            }
            for (const auto& p : bordes) canvas.asignarPixel(p.first, p.second, color);
        } else if (tipo == "mirror") {
            const std::string axis = aMinusculas(op.value("axis", "horizontal"));
            const bool soloSiVacio = op.value("onlyEmpty", false);
            if (axis == "horizontal" || axis == "x" || axis == "h") {
                for (int y = 0; y < canvas.alto; ++y) {
                    for (int x = 0; x < canvas.ancho / 2; ++x) {
                        const int src = canvas.obtenerPixel(x, y);
                        const int mx = canvas.ancho - 1 - x;
                        if (!soloSiVacio || canvas.obtenerPixel(mx, y) == -1) {
                            canvas.asignarPixel(mx, y, src);
                        }
                    }
                }
            } else if (axis == "vertical" || axis == "y" || axis == "v") {
                for (int y = 0; y < canvas.alto / 2; ++y) {
                    const int my = canvas.alto - 1 - y;
                    for (int x = 0; x < canvas.ancho; ++x) {
                        const int src = canvas.obtenerPixel(x, y);
                        if (!soloSiVacio || canvas.obtenerPixel(x, my) == -1) {
                            canvas.asignarPixel(x, my, src);
                        }
                    }
                }
            } else {
                error = "Eje de mirror invalido: " + axis + " (usa horizontal o vertical)";
                return false;
            }
        } else {
            error = "Operacion de pixel art desconocida: " + tipo;
            return false;
        }
        ++operacionesAplicadas;
    }
    return true;
}

nlohmann::json renderizarCanvasPixelArt(const fs::path& destinoPng, const nlohmann::json& spec,
                                        std::string& error) {
    error.clear();
    if (!spec.is_object()) {
        error = "La especificacion de pixel art debe ser un objeto JSON";
        return nullptr;
    }

    int ancho = spec.value("width", spec.value("size", 16));
    int alto = spec.value("height", spec.value("size", ancho));
    if (ancho < 1 || ancho > kCanvasMaxLado || alto < 1 || alto > kCanvasMaxLado) {
        error = "width/height deben estar entre 1 y " + std::to_string(kCanvasMaxLado);
        return nullptr;
    }

    std::vector<ColorRgb8> paleta;
    if (spec.contains("palette") && spec["palette"].is_array() && !spec["palette"].empty()) {
        if (!parsearPaletaDesdeJson(spec["palette"], paleta, error)) return nullptr;
    } else if (spec.contains("palettePreset") && spec["palettePreset"].is_string()) {
        std::vector<std::string> hexes;
        if (!paletaPreset(spec["palettePreset"].get<std::string>(), hexes)) {
            error = "Preset de paleta desconocido: " + spec["palettePreset"].get<std::string>();
            return nullptr;
        }
        for (const auto& hx : hexes) {
            ColorRgb8 c;
            if (parsearColorHex(hx, c)) paleta.push_back(c);
        }
    } else {
        std::vector<std::string> hexes;
        paletaPreset("endesga16", hexes);
        for (const auto& hx : hexes) {
            ColorRgb8 c;
            if (parsearColorHex(hx, c)) paleta.push_back(c);
        }
    }

    CanvasPixelArt canvas;
    canvas.inicializar(ancho, alto, paleta, -1);

    // Cargar imagen base opcional (mapeando cada pixel opaco al color mas cercano de la paleta).
    if (spec.contains("baseImage") && spec["baseImage"].is_string() &&
        !spec["baseImage"].get<std::string>().empty()) {
        int bw = 0, bh = 0;
        std::vector<std::uint8_t> baseRgba;
        if (!cargarPngRgba(fs::path(spec["baseImage"].get<std::string>()), bw, bh, baseRgba, error)) {
            return nullptr;
        }
        for (int y = 0; y < alto; ++y) {
            const int sy = std::min(bh - 1, (y * bh) / alto);
            for (int x = 0; x < ancho; ++x) {
                const int sx = std::min(bw - 1, (x * bw) / ancho);
                const auto* p = &baseRgba[(static_cast<std::size_t>(sy) * static_cast<std::size_t>(bw) +
                                           static_cast<std::size_t>(sx)) * 4u];
                if (p[3] < 128) {
                    canvas.asignarPixel(x, y, -1);
                } else {
                    canvas.asignarPixel(x, y, indicePaletaMasCercano(ColorRgb8{p[0], p[1], p[2], 255},
                                                                     paleta, MetricaColor::Redmean));
                }
            }
        }
    }

    // Cargar matriz previa opcional `pixelData`.
    if (spec.contains("pixelData") && spec["pixelData"].is_array()) {
        const auto& filas = spec["pixelData"];
        for (int y = 0; y < alto && y < static_cast<int>(filas.size()); ++y) {
            if (!filas[static_cast<std::size_t>(y)].is_array()) continue;
            const auto& fila = filas[static_cast<std::size_t>(y)];
            for (int x = 0; x < ancho && x < static_cast<int>(fila.size()); ++x) {
                if (!fila[static_cast<std::size_t>(x)].is_number_integer()) continue;
                const int idx = fila[static_cast<std::size_t>(x)].get<int>();
                if (idx >= -1 && idx < static_cast<int>(paleta.size())) {
                    canvas.asignarPixel(x, y, idx);
                }
            }
        }
    }

    int opsAplicadas = 0;
    if (spec.contains("ops") && !spec["ops"].is_null()) {
        if (!aplicarOperacionesPixelArt(canvas, spec["ops"], opsAplicadas, error)) {
            return nullptr;
        }
    }

    const auto rgba = canvas.aRgba8();
    if (!guardarPngRgba(destinoPng, canvas.ancho, canvas.alto, rgba.data(), error)) {
        return nullptr;
    }

    std::string previewRuta;
    if (spec.contains("previewOutput") && spec["previewOutput"].is_string() &&
        !spec["previewOutput"].get<std::string>().empty()) {
        const fs::path pOut(spec["previewOutput"].get<std::string>());
        const int pSize = std::max(canvas.ancho, std::min(2048, spec.value("previewSize", 512)));
        const bool pGrid = spec.value("previewGrid", false);
        int pw = 0, ph = 0;
        const auto pRgba = escalarNearestPreview(canvas, pSize, pGrid, pw, ph);
        if (!guardarPngRgba(pOut, pw, ph, pRgba.data(), error)) {
            return nullptr;
        }
        previewRuta = pOut.string();
    }

    nlohmann::json palHex = nlohmann::json::array();
    nlohmann::json leyenda = nlohmann::json::object();
    leyenda["."] = "transparent";
    for (std::size_t i = 0; i < paleta.size(); ++i) {
        const std::string hx = colorAHex(paleta[i]);
        palHex.push_back(hx);
        leyenda[std::string(1, simboloParaIndice(static_cast<int>(i)))] = hx;
    }

    nlohmann::json res = {
        {"output", destinoPng.string()},
        {"width", canvas.ancho},
        {"height", canvas.alto},
        {"palette", std::move(palHex)},
        {"opsApplied", opsAplicadas},
    };
    if (!previewRuta.empty()) res["previewOutput"] = previewRuta;
    if (spec.value("includeGrid", true)) {
        res["grid"] = canvas.aGrillaAscii();
        res["legend"] = std::move(leyenda);
    }
    if (spec.value("includePixelData", true)) {
        res["pixelData"] = canvas.aJsonPixelData();
    }
    return res;
}

nlohmann::json extraerPaleta(const fs::path& origen, int maxColors, std::string& error) {
    error.clear();
    if (maxColors < 2 || maxColors > 64) {
        error = "maxColors debe estar entre 2 y 64";
        return nullptr;
    }
    int w = 0, h = 0;
    std::vector<std::uint8_t> rgba;
    if (!cargarPngRgba(origen, w, h, rgba, error)) return nullptr;

    std::vector<ColorRgb8> opacos;
    opacos.reserve(static_cast<std::size_t>(w) * static_cast<std::size_t>(h));
    for (std::size_t i = 0; i < rgba.size(); i += 4u) {
        if (rgba[i + 3u] >= 128) {
            opacos.push_back(ColorRgb8{rgba[i], rgba[i + 1u], rgba[i + 2u], 255});
        }
    }

    const auto paleta = extraerPaletaMedianCut(opacos, maxColors);
    nlohmann::json colores = nlohmann::json::array();
    for (const auto& c : paleta) colores.push_back(colorAHex(c));
    return {
        {"input", origen.string()},
        {"width", w},
        {"height", h},
        {"count", colores.size()},
        {"colors", std::move(colores)},
    };
}

nlohmann::json cuantizarPixelArt(const fs::path& origen, const fs::path& destinoPng,
                                 const OpcionesCuantizacionPixelArt& opciones, std::string& error) {
    error.clear();
    int srcW = 0, srcH = 0;
    std::vector<std::uint8_t> srcRgba;
    if (!cargarPngRgba(origen, srcW, srcH, srcRgba, error)) return nullptr;

    int dstW = srcW;
    int dstH = srcH;
    if (opciones.scaleFactor > 0) {
        dstW = std::max(1, srcW / opciones.scaleFactor);
        dstH = std::max(1, srcH / opciones.scaleFactor);
    } else if (opciones.targetWidth > 0 || opciones.targetHeight > 0) {
        dstW = opciones.targetWidth > 0 ? opciones.targetWidth
                                        : std::max(1, (srcW * opciones.targetHeight) / srcH);
        dstH = opciones.targetHeight > 0 ? opciones.targetHeight
                                         : std::max(1, (srcH * opciones.targetWidth) / srcW);
    }
    if (dstW < 1 || dstW > 2048 || dstH < 1 || dstH > 2048) {
        error = "Dimensiones de salida fuera de rango (1..2048)";
        return nullptr;
    }

    // Paso 1: downscale al tamanio objetivo segun el modo elegido.
    std::vector<ColorRgb8> reducida(static_cast<std::size_t>(dstW) * static_cast<std::size_t>(dstH));
    for (int y = 0; y < dstH; ++y) {
        const int sy0 = (y * srcH) / dstH;
        const int sy1 = std::max(sy0 + 1, ((y + 1) * srcH) / dstH);
        for (int x = 0; x < dstW; ++x) {
            const int sx0 = (x * srcW) / dstW;
            const int sx1 = std::max(sx0 + 1, ((x + 1) * srcW) / dstW);
            auto& dst = reducida[static_cast<std::size_t>(y) * static_cast<std::size_t>(dstW) +
                                 static_cast<std::size_t>(x)];

            if (opciones.modo == ModoCuantizacion::Nearest) {
                const int cx = std::min(srcW - 1, (sx0 + sx1) / 2);
                const int cy = std::min(srcH - 1, (sy0 + sy1) / 2);
                const auto* p = &srcRgba[(static_cast<std::size_t>(cy) * static_cast<std::size_t>(srcW) +
                                          static_cast<std::size_t>(cx)) * 4u];
                dst = ColorRgb8{p[0], p[1], p[2], static_cast<std::uint8_t>(p[3] >= 128 ? 255 : 0)};
            } else if (opciones.modo == ModoCuantizacion::CellMode) {
                // Moda dominante cuantizada a 5 bits por canal dentro de la celda NxN:
                // elimina el jitter de difusion de Pixel Art XL y conserva bordes limpios.
                std::unordered_map<std::uint32_t, std::array<std::uint64_t, 4>> bins;
                int opacos = 0, total = 0;
                for (int sy = sy0; sy < sy1 && sy < srcH; ++sy) {
                    for (int sx = sx0; sx < sx1 && sx < srcW; ++sx) {
                        const auto* p = &srcRgba[(static_cast<std::size_t>(sy) * static_cast<std::size_t>(srcW) +
                                                  static_cast<std::size_t>(sx)) * 4u];
                        ++total;
                        if (p[3] < 128) continue;
                        ++opacos;
                        const std::uint32_t key = (static_cast<std::uint32_t>(p[0] >> 3u) << 10u) |
                                                  (static_cast<std::uint32_t>(p[1] >> 3u) << 5u) |
                                                  static_cast<std::uint32_t>(p[2] >> 3u);
                        auto& acc = bins[key];
                        acc[0] += p[0];
                        acc[1] += p[1];
                        acc[2] += p[2];
                        acc[3] += 1u;
                    }
                }
                if (opacos * 2 < total || bins.empty()) {
                    dst = ColorRgb8{0, 0, 0, 0};
                } else {
                    std::uint64_t mejorCnt = 0;
                    std::uint32_t mejorKey = 0;
                    std::array<std::uint64_t, 4> mejorAcc{0, 0, 0, 1};
                    for (const auto& kv : bins) {
                        if (kv.second[3] > mejorCnt ||
                            (kv.second[3] == mejorCnt && kv.first < mejorKey)) {
                            mejorCnt = kv.second[3];
                            mejorKey = kv.first;
                            mejorAcc = kv.second;
                        }
                    }
                    dst = ColorRgb8{
                        static_cast<std::uint8_t>(mejorAcc[0] / mejorAcc[3]),
                        static_cast<std::uint8_t>(mejorAcc[1] / mejorAcc[3]),
                        static_cast<std::uint8_t>(mejorAcc[2] / mejorAcc[3]),
                        255,
                    };
                }
            } else {
                // Box filter promedio antes de cuantizar (ideal para fotos -> sprite).
                std::uint64_t sr = 0, sg = 0, sb = 0, opacos = 0, total = 0;
                for (int sy = sy0; sy < sy1 && sy < srcH; ++sy) {
                    for (int sx = sx0; sx < sx1 && sx < srcW; ++sx) {
                        const auto* p = &srcRgba[(static_cast<std::size_t>(sy) * static_cast<std::size_t>(srcW) +
                                                  static_cast<std::size_t>(sx)) * 4u];
                        ++total;
                        if (p[3] < 128) continue;
                        sr += p[0]; sg += p[1]; sb += p[2]; ++opacos;
                    }
                }
                if (opacos * 2 < total || opacos == 0) {
                    dst = ColorRgb8{0, 0, 0, 0};
                } else {
                    dst = ColorRgb8{
                        static_cast<std::uint8_t>(sr / opacos),
                        static_cast<std::uint8_t>(sg / opacos),
                        static_cast<std::uint8_t>(sb / opacos),
                        255,
                    };
                }
            }
        }
    }

    // Paso 2: limpieza de fondo opcional.
    const double tolSq = static_cast<double>(opciones.toleranciaFondo) *
                         static_cast<double>(opciones.toleranciaFondo) * 3.0;
    if (opciones.limpiezaFondo == LimpiezaFondo::ChromaKey) {
        for (auto& c : reducida) {
            if (c.a >= 128 && distanciaColor(c, opciones.chromaKey, MetricaColor::Rgb) <= tolSq) {
                c = ColorRgb8{0, 0, 0, 0};
            }
        }
    } else if (opciones.limpiezaFondo == LimpiezaFondo::BorderFlood) {
        // Toma el color de la esquina (0,0) como semilla de fondo y limpia por flood-fill desde los 4 bordes.
        const ColorRgb8 refBg = reducida[0];
        if (refBg.a >= 128) {
            std::vector<std::uint8_t> visitado(reducida.size(), 0u);
            std::queue<std::pair<int, int>> cola;
            auto intentarAgregar = [&](int x, int y) {
                const std::size_t idx = static_cast<std::size_t>(y) * static_cast<std::size_t>(dstW) +
                                        static_cast<std::size_t>(x);
                if (visitado[idx]) return;
                const auto& c = reducida[idx];
                if (c.a < 128 || distanciaColor(c, refBg, MetricaColor::Rgb) <= tolSq) {
                    visitado[idx] = 1u;
                    cola.push({x, y});
                }
            };
            for (int x = 0; x < dstW; ++x) {
                intentarAgregar(x, 0);
                intentarAgregar(x, dstH - 1);
            }
            for (int y = 0; y < dstH; ++y) {
                intentarAgregar(0, y);
                intentarAgregar(dstW - 1, y);
            }
            static constexpr int kDirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            while (!cola.empty()) {
                const auto [px, py] = cola.front();
                cola.pop();
                reducida[static_cast<std::size_t>(py) * static_cast<std::size_t>(dstW) +
                         static_cast<std::size_t>(px)] = ColorRgb8{0, 0, 0, 0};
                for (const auto& d : kDirs) {
                    const int nx = px + d[0], ny = py + d[1];
                    if (nx >= 0 && nx < dstW && ny >= 0 && ny < dstH) intentarAgregar(nx, ny);
                }
            }
        }
    }

    // Paso 3: resolver paleta y remapear (con dithering Bayer 4x4 opcional).
    std::vector<ColorRgb8> paleta = opciones.paleta;
    if (paleta.empty() && opciones.maxColors > 0) {
        std::vector<ColorRgb8> opacos;
        opacos.reserve(reducida.size());
        for (const auto& c : reducida) {
            if (c.a >= 128) opacos.push_back(c);
        }
        paleta = extraerPaletaMedianCut(opacos, opciones.maxColors);
    }

    static constexpr int kBayer4[4][4] = {
        {0, 8, 2, 10},
        {12, 4, 14, 6},
        {3, 11, 1, 9},
        {15, 7, 13, 5},
    };

    CanvasPixelArt canvas;
    std::vector<std::uint8_t> outRgba(static_cast<std::size_t>(dstW) * static_cast<std::size_t>(dstH) * 4u, 0u);
    if (!paleta.empty()) {
        canvas.inicializar(dstW, dstH, paleta, -1);
        for (int y = 0; y < dstH; ++y) {
            for (int x = 0; x < dstW; ++x) {
                ColorRgb8 c = reducida[static_cast<std::size_t>(y) * static_cast<std::size_t>(dstW) +
                                       static_cast<std::size_t>(x)];
                if (c.a < 128) continue;
                if (opciones.dither == ModoDither::Bayer4) {
                    const int delta = static_cast<int>(std::lround(((kBayer4[y & 3][x & 3] + 0.5) / 16.0 - 0.5) * 32.0));
                    c.r = static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(c.r) + delta, 0, 255));
                    c.g = static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(c.g) + delta, 0, 255));
                    c.b = static_cast<std::uint8_t>(std::clamp<int>(static_cast<int>(c.b) + delta, 0, 255));
                }
                const int idx = indicePaletaMasCercano(c, paleta, opciones.metrica);
                canvas.asignarPixel(x, y, idx);
            }
        }
        outRgba = canvas.aRgba8();
    } else {
        for (std::size_t i = 0; i < reducida.size(); ++i) {
            outRgba[i * 4u + 0u] = reducida[i].r;
            outRgba[i * 4u + 1u] = reducida[i].g;
            outRgba[i * 4u + 2u] = reducida[i].b;
            outRgba[i * 4u + 3u] = reducida[i].a;
        }
    }

    if (!guardarPngRgba(destinoPng, dstW, dstH, outRgba.data(), error)) return nullptr;

    nlohmann::json palHex = nlohmann::json::array();
    for (const auto& c : paleta) palHex.push_back(colorAHex(c));

    nlohmann::json res = {
        {"input", origen.string()},
        {"output", destinoPng.string()},
        {"sourceWidth", srcW},
        {"sourceHeight", srcH},
        {"width", dstW},
        {"height", dstH},
        {"palette", std::move(palHex)},
    };
    if (!paleta.empty() && opciones.incluirGrillaAscii) res["grid"] = canvas.aGrillaAscii();
    if (!paleta.empty() && opciones.incluirPixelData) res["pixelData"] = canvas.aJsonPixelData();
    return res;
}

nlohmann::json generarAutotiles16DesdeCanvas(const CanvasPixelArt& tileBase,
                                             const OpcionesAutotile16& opciones, std::string& error) {
    error.clear();
    if (tileBase.ancho < 4 || tileBase.alto < 4 || tileBase.paleta.empty()) {
        error = "El tile base debe tener al menos 4x4 pixeles y una paleta no vacia";
        return nullptr;
    }
    if (opciones.directorioIndividuales.empty() && opciones.rutaSpritesheet.empty()) {
        error = "Debe indicarse al menos 'directorioIndividuales' o 'rutaSpritesheet'";
        return nullptr;
    }

    std::array<CanvasPixelArt, 16> variantes;
    for (int mask = 0; mask < 16; ++mask) {
        variantes[static_cast<std::size_t>(mask)] =
            construirVarianteAutotile(tileBase, mask, opciones.esquinasRedondeadas);
    }

    nlohmann::json archivosIndividuales = nlohmann::json::array();
    if (!opciones.directorioIndividuales.empty()) {
        std::error_code ec;
        fs::create_directories(opciones.directorioIndividuales, ec);
        if (ec) {
            error = "No se pudo crear " + opciones.directorioIndividuales.string() + ": " + ec.message();
            return nullptr;
        }
        const std::string prefijo = opciones.prefijo.empty() ? "tile" : opciones.prefijo;
        for (int mask = 0; mask < 16; ++mask) {
            char sufijo[16];
            std::snprintf(sufijo, sizeof(sufijo), "_%02d.png", mask);
            const fs::path ruta = opciones.directorioIndividuales / (prefijo + sufijo);
            const auto rgba = variantes[static_cast<std::size_t>(mask)].aRgba8();
            if (!guardarPngRgba(ruta, tileBase.ancho, tileBase.alto, rgba.data(), error)) return nullptr;
            archivosIndividuales.push_back(ruta.string());
        }
    }

    std::string rutaSheetStr;
    const int sheetW = tileBase.ancho * 4;
    const int sheetH = tileBase.alto * 4;
    if (!opciones.rutaSpritesheet.empty()) {
        std::vector<std::uint8_t> sheet(static_cast<std::size_t>(sheetW) * static_cast<std::size_t>(sheetH) * 4u, 0u);
        for (int mask = 0; mask < 16; ++mask) {
            const int col = mask % 4;
            const int row = mask / 4;
            const auto rgba = variantes[static_cast<std::size_t>(mask)].aRgba8();
            for (int y = 0; y < tileBase.alto; ++y) {
                for (int x = 0; x < tileBase.ancho; ++x) {
                    const std::size_t srcIdx = (static_cast<std::size_t>(y) * static_cast<std::size_t>(tileBase.ancho) +
                                                static_cast<std::size_t>(x)) * 4u;
                    const std::size_t dstIdx =
                        (static_cast<std::size_t>(row * tileBase.alto + y) * static_cast<std::size_t>(sheetW) +
                         static_cast<std::size_t>(col * tileBase.ancho + x)) * 4u;
                    for (int k = 0; k < 4; ++k) sheet[dstIdx + k] = rgba[srcIdx + k];
                }
            }
        }
        if (!guardarPngRgba(opciones.rutaSpritesheet, sheetW, sheetH, sheet.data(), error)) return nullptr;
        rutaSheetStr = opciones.rutaSpritesheet.string();
    }

    std::string rutaJsonStr;
    if (!opciones.rutaTilesetJson.empty()) {
        if (opciones.rutaSpritesheet.empty()) {
            error = "rutaTilesetJson requiere rutaSpritesheet para referenciar la imagen";
            return nullptr;
        }
        std::error_code ec;
        if (opciones.rutaTilesetJson.has_parent_path()) {
            fs::create_directories(opciones.rutaTilesetJson.parent_path(), ec);
        }
        fs::path imgRel = fs::relative(opciones.rutaSpritesheet, opciones.rutaTilesetJson.parent_path(), ec);
        const std::string imgField = (!ec && !imgRel.empty()) ? imgRel.generic_string()
                                                              : opciones.rutaSpritesheet.filename().generic_string();
        nlohmann::json tiled = {
            {"columns", 4},
            {"image", imgField},
            {"imageheight", sheetH},
            {"imagewidth", sheetW},
            {"margin", 0},
            {"name", opciones.nombreTileset.empty() ? "autotile" : opciones.nombreTileset},
            {"spacing", 0},
            {"tilecount", 16},
            {"tiledversion", "1.10.2"},
            {"tileheight", tileBase.alto},
            {"tilewidth", tileBase.ancho},
            {"type", "tileset"},
            {"version", "1.10"},
        };
        std::ofstream out(opciones.rutaTilesetJson, std::ios::binary | std::ios::trunc);
        if (!out) {
            error = "No se pudo escribir " + opciones.rutaTilesetJson.string();
            return nullptr;
        }
        out << tiled.dump(2) << '\n';
        if (!out) {
            error = "Error escribiendo " + opciones.rutaTilesetJson.string();
            return nullptr;
        }
        rutaJsonStr = opciones.rutaTilesetJson.string();
    }

    nlohmann::json res = {
        {"tileWidth", tileBase.ancho},
        {"tileHeight", tileBase.alto},
        {"variantCount", 16},
        {"columns", 4},
        {"rows", 4},
        {"bitmaskLayout", "N=1,E=2,S=4,W=8"},
    };
    if (!archivosIndividuales.empty()) res["files"] = std::move(archivosIndividuales);
    if (!rutaSheetStr.empty()) res["spritesheet"] = rutaSheetStr;
    if (!rutaJsonStr.empty()) res["tilesetJson"] = rutaJsonStr;
    return res;
}

nlohmann::json generarAutotiles16(const fs::path& tileBasePng, const OpcionesAutotile16& opciones,
                                  std::string& error) {
    error.clear();
    int w = 0, h = 0;
    std::vector<std::uint8_t> rgba;
    if (!cargarPngRgba(tileBasePng, w, h, rgba, error)) return nullptr;

    // Construimos la paleta exacta de los colores unicos presentes en el tile base (hasta 256).
    std::vector<ColorRgb8> opacos;
    opacos.reserve(static_cast<std::size_t>(w) * static_cast<std::size_t>(h));
    for (std::size_t i = 0; i < rgba.size(); i += 4u) {
        if (rgba[i + 3u] >= 128) opacos.push_back(ColorRgb8{rgba[i], rgba[i + 1u], rgba[i + 2u], 255});
    }
    const auto paleta = extraerPaletaMedianCut(opacos, kPaletaMaxColores);

    CanvasPixelArt base;
    base.inicializar(w, h, paleta, -1);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const auto* p = &rgba[(static_cast<std::size_t>(y) * static_cast<std::size_t>(w) +
                                   static_cast<std::size_t>(x)) * 4u];
            if (p[3] >= 128) {
                base.asignarPixel(x, y, indicePaletaMasCercano(ColorRgb8{p[0], p[1], p[2], 255},
                                                               paleta, MetricaColor::Redmean));
            }
        }
    }
    return generarAutotiles16DesdeCanvas(base, opciones, error);
}

}  // namespace funshi::assets
