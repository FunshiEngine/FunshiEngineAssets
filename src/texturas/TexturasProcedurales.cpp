/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
#include "funshi_assets/TexturasProcedurales.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <vector>

namespace funshi::assets {

namespace fs = std::filesystem;

namespace {

std::string minusculasLocal(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

float clamp01(float v) { return std::max(0.0f, std::min(1.0f, v)); }

std::uint8_t byte01(float v) {
    return static_cast<std::uint8_t>(std::lround(clamp01(v) * 255.0f));
}

float hash2d(int x, int y, unsigned int seed) {
    std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u +
                      static_cast<std::uint32_t>(y) * 668265263u + seed * 1442695041u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= (h >> 16);
    return static_cast<float>(h & 0x00FFFFFFu) / static_cast<float>(0x00FFFFFFu);
}

// Ruido periodico (tileable en [0, period)) para que las texturas 3D repitan sin costuras.
float valueNoiseTile(float u, float v, int period, unsigned int seed) {
    const float fx = u * static_cast<float>(period);
    const float fy = v * static_cast<float>(period);
    const int x0 = static_cast<int>(std::floor(fx));
    const int y0 = static_cast<int>(std::floor(fy));
    const float tx = fx - static_cast<float>(x0);
    const float ty = fy - static_cast<float>(y0);
    const float sx = tx * tx * (3.0f - 2.0f * tx);
    const float sy = ty * ty * (3.0f - 2.0f * ty);

    auto modP = [period](int a) {
        int r = a % period;
        return r < 0 ? r + period : r;
    };
    const int ix0 = modP(x0), ix1 = modP(x0 + 1);
    const int iy0 = modP(y0), iy1 = modP(y0 + 1);

    const float v00 = hash2d(ix0, iy0, seed);
    const float v10 = hash2d(ix1, iy0, seed);
    const float v01 = hash2d(ix0, iy1, seed);
    const float v11 = hash2d(ix1, iy1, seed);
    const float a = v00 + (v10 - v00) * sx;
    const float b = v01 + (v11 - v01) * sx;
    return a + (b - a) * sy;
}

float fbmTile(float u, float v, int basePeriod, int octaves, unsigned int seed) {
    float sum = 0.0f;
    float amp = 0.5f;
    float norm = 0.0f;
    int p = std::max(2, basePeriod);
    for (int i = 0; i < octaves; ++i) {
        sum += amp * valueNoiseTile(u, v, p, seed + static_cast<unsigned int>(i) * 97u);
        norm += amp;
        amp *= 0.5f;
        p *= 2;
    }
    return norm > 0.0f ? (sum / norm) : 0.5f;
}

struct MuestraPbr {
    float r = 0.7f, g = 0.7f, b = 0.7f;
    float altura = 0.5f;
    float especular = 0.25f;
};

void mezclarRgb(float& r, float& g, float& b, float tr, float tg, float tb, float t) {
    const float k = clamp01(t);
    r = r + (tr - r) * k;
    g = g + (tg - g) * k;
    b = b + (tb - b) * k;
}

// Dibujo stencil simple de la letra 'A' o 'B' centrada en [0.22..0.78].
bool enLetraSitio(float u, float v, bool esB) {
    if (u < 0.28f || u > 0.72f || v < 0.22f || v > 0.78f) return false;
    const float lx = (u - 0.28f) / 0.44f;  // 0..1
    const float ly = (v - 0.22f) / 0.56f;  // 0..1 (arriba -> abajo)
    if (!esB) {
        // Letra A
        const float centroIzq = 0.5f - ly * 0.40f;
        const float centroDer = 0.5f + ly * 0.40f;
        const bool piernaIzq = std::fabs(lx - centroIzq) < 0.11f;
        const bool piernaDer = std::fabs(lx - centroDer) < 0.11f;
        const bool barra = (ly > 0.56f && ly < 0.70f && lx > centroIzq && lx < centroDer);
        return piernaIzq || piernaDer || barra;
    }
    // Letra B
    const bool palo = lx < 0.24f;
    const bool top = ly < 0.15f && lx < 0.76f;
    const bool mid = ly > 0.43f && ly < 0.57f && lx < 0.76f;
    const bool bot = ly > 0.85f && lx < 0.78f;
    const bool arcoSup = (ly >= 0.08f && ly <= 0.50f && lx >= 0.64f && lx <= 0.88f);
    const bool arcoInf = (ly >= 0.50f && ly <= 0.92f && lx >= 0.68f && lx <= 0.92f);
    return palo || top || mid || bot || arcoSup || arcoInf;
}

MuestraPbr evaluarPatron(PatronTextura patron, float u, float v, const ColorRgba& base,
                         const ColorRgba& acento, unsigned int seed) {
    MuestraPbr m;
    const float nFino = fbmTile(u, v, 8, 4, seed);
    const float nMicro = valueNoiseTile(u, v, 32, seed + 511u);

    switch (patron) {
        case PatronTextura::Arenisca: {
            // Bloques grandes de piedra arenisca estilo Dust2 con mortero y erosion.
            const int filas = 4;
            const int cols = 2;
            const float fy = v * static_cast<float>(filas);
            const int fila = static_cast<int>(std::floor(fy));
            const float lv = fy - static_cast<float>(fila);
            const float desfase = (fila % 2 == 0) ? 0.0f : 0.5f;
            const float fx = (u + desfase / static_cast<float>(cols)) * static_cast<float>(cols);
            const int col = static_cast<int>(std::floor(fx));
            const float lu = fx - static_cast<float>(col);

            const float junta = 0.045f;
            const bool mortero = (lv < junta || lv > 1.0f - junta || lu < junta * 0.65f ||
                                  lu > 1.0f - junta * 0.65f);
            const float varBloque = (hash2d(col % cols, fila % filas, seed + 17u) - 0.5f) * 0.12f;
            const float grano = (nFino - 0.5f) * 0.22f + (nMicro - 0.5f) * 0.08f;

            m.r = base.r + varBloque + grano;
            m.g = base.g + varBloque * 0.9f + grano * 0.95f;
            m.b = base.b + varBloque * 0.7f + grano * 0.85f;
            m.altura = 0.68f + (nFino - 0.5f) * 0.28f + (nMicro - 0.5f) * 0.08f;
            m.especular = 0.14f + nFino * 0.10f;

            if (mortero) {
                mezclarRgb(m.r, m.g, m.b, acento.r * 0.72f, acento.g * 0.70f, acento.b * 0.65f, 0.80f);
                m.altura = 0.16f + nMicro * 0.08f;
                m.especular = 0.06f;
            }
            break;
        }
        case PatronTextura::Ladrillo: {
            const int filas = 8;
            const int cols = 4;
            const float fy = v * static_cast<float>(filas);
            const int fila = static_cast<int>(std::floor(fy));
            const float lv = fy - static_cast<float>(fila);
            const float fx = (u + ((fila % 2) ? 0.125f : 0.0f)) * static_cast<float>(cols);
            const int col = static_cast<int>(std::floor(fx));
            const float lu = fx - static_cast<float>(col);
            const bool mortero = (lv < 0.09f || lv > 0.91f || lu < 0.045f || lu > 0.955f);
            const float varB = (hash2d(col % cols, fila % filas, seed + 31u) - 0.5f) * 0.16f;
            m.r = base.r + varB + (nFino - 0.5f) * 0.16f;
            m.g = base.g + varB * 0.7f + (nFino - 0.5f) * 0.14f;
            m.b = base.b + varB * 0.5f + (nFino - 0.5f) * 0.12f;
            m.altura = 0.75f + (nFino - 0.5f) * 0.22f;
            m.especular = 0.18f;
            if (mortero) {
                m.r = acento.r; m.g = acento.g; m.b = acento.b;
                m.altura = 0.15f;
                m.especular = 0.06f;
            }
            break;
        }
        case PatronTextura::CajaMadera: {
            // Caja militar de madera: tablones horizontales + marco perimetral + liston diagonal + clavos.
            const float veta = fbmTile(u * 1.0f, v * 4.0f, 8, 4, seed + 101u);
            const int tablon = static_cast<int>(std::floor(v * 6.0f));
            const float lv = v * 6.0f - static_cast<float>(tablon);
            const float varT = (hash2d(tablon, 0, seed + 43u) - 0.5f) * 0.10f;

            m.r = base.r + varT + (veta - 0.5f) * 0.20f;
            m.g = base.g + varT * 0.85f + (veta - 0.5f) * 0.17f;
            m.b = base.b + varT * 0.65f + (veta - 0.5f) * 0.12f;
            m.altura = 0.52f + (veta - 0.5f) * 0.16f;
            m.especular = 0.18f;

            // Ranura entre tablones
            if (lv < 0.045f || lv > 0.955f) {
                m.r *= 0.48f; m.g *= 0.45f; m.b *= 0.42f;
                m.altura = 0.14f;
            }
            // Marco perimetral y refuerzo diagonal
            const float borde = 0.105f;
            const bool enMarco = (u < borde || u > 1.0f - borde || v < borde || v > 1.0f - borde);
            const bool enDiag = std::fabs((u - v)) < 0.065f &&
                                u > borde * 0.7f && u < 1.0f - borde * 0.7f &&
                                v > borde * 0.7f && v < 1.0f - borde * 0.7f;
            if (enMarco || enDiag) {
                const float vM = fbmTile(u * 2.0f, v * 2.0f, 8, 3, seed + 203u);
                m.r = acento.r + (vM - 0.5f) * 0.14f;
                m.g = acento.g + (vM - 0.5f) * 0.12f;
                m.b = acento.b + (vM - 0.5f) * 0.09f;
                m.altura = 0.84f + (vM - 0.5f) * 0.10f;
                m.especular = 0.24f;
                // Sombra sutil en el borde interno del marco
                const bool bordeInterno =
                    (std::fabs(u - borde) < 0.015f || std::fabs(u - (1.0f - borde)) < 0.015f ||
                     std::fabs(v - borde) < 0.015f || std::fabs(v - (1.0f - borde)) < 0.015f);
                if (bordeInterno && enMarco) {
                    m.r *= 0.65f; m.g *= 0.65f; m.b *= 0.65f;
                    m.altura = 0.42f;
                }
            }
            // Clavos metalicos en las 4 esquinas del marco
            for (float cx : {0.052f, 0.948f}) {
                for (float cy : {0.052f, 0.948f}) {
                    const float dx = u - cx, dy = v - cy;
                    if (dx * dx + dy * dy < 0.016f * 0.016f) {
                        m.r = 0.28f; m.g = 0.29f; m.b = 0.31f;
                        m.altura = 0.96f;
                        m.especular = 0.75f;
                    }
                }
            }
            break;
        }
        case PatronTextura::Concreto: {
            const float manchas = fbmTile(u, v, 4, 4, seed + 71u);
            const float grano = (nFino - 0.5f) * 0.18f + (manchas - 0.5f) * 0.16f + (nMicro - 0.5f) * 0.09f;
            m.r = base.r + grano;
            m.g = base.g + grano;
            m.b = base.b + grano * 0.95f;
            m.altura = 0.55f + (nFino - 0.5f) * 0.24f + (nMicro - 0.5f) * 0.10f;
            m.especular = 0.16f + manchas * 0.12f;
            // Juntas de dilatacion
            if (u < 0.018f || u > 0.982f || v < 0.018f || v > 0.982f) {
                mezclarRgb(m.r, m.g, m.b, acento.r * 0.55f, acento.g * 0.55f, acento.b * 0.55f, 0.65f);
                m.altura = 0.20f;
                m.especular = 0.05f;
            }
            break;
        }
        case PatronTextura::Metal: {
            const float cepillado = fbmTile(u * 1.0f, v * 6.0f, 8, 3, seed + 307u);
            const float rayas = (cepillado - 0.5f) * 0.16f + (nMicro - 0.5f) * 0.05f;
            m.r = base.r + rayas;
            m.g = base.g + rayas;
            m.b = base.b + rayas * 1.05f;
            m.altura = 0.60f + (cepillado - 0.5f) * 0.14f;
            m.especular = 0.78f + (cepillado - 0.5f) * 0.16f;
            // Paneles con borde y remaches
            if (u < 0.025f || u > 0.975f || v < 0.025f || v > 0.975f ||
                std::fabs(u - 0.5f) < 0.012f) {
                m.r *= 0.60f; m.g *= 0.62f; m.b *= 0.65f;
                m.altura = 0.25f;
                m.especular = 0.35f;
            }
            for (float rx : {0.06f, 0.44f, 0.56f, 0.94f}) {
                for (float ry : {0.08f, 0.50f, 0.92f}) {
                    const float dx = u - rx, dy = v - ry;
                    if (dx * dx + dy * dy < 0.014f * 0.014f) {
                        m.r = acento.r; m.g = acento.g; m.b = acento.b;
                        m.altura = 0.95f;
                        m.especular = 0.92f;
                    }
                }
            }
            break;
        }
        case PatronTextura::SitioBombaA:
        case PatronTextura::SitioBombaB: {
            const float grano = (nFino - 0.5f) * 0.18f + (nMicro - 0.5f) * 0.07f;
            m.r = base.r + grano;
            m.g = base.g + grano;
            m.b = base.b + grano;
            m.altura = 0.52f + (nFino - 0.5f) * 0.18f;
            m.especular = 0.16f;

            // Marco de peligro con franjas diagonales
            const bool borde = (u < 0.09f || u > 0.91f || v < 0.09f || v > 0.91f);
            if (borde) {
                const int banda = static_cast<int>(std::floor((u + v) * 14.0f));
                if (banda % 2 == 0) {
                    m.r = acento.r; m.g = acento.g; m.b = acento.b;
                } else {
                    m.r = 0.14f; m.g = 0.14f; m.b = 0.15f;
                }
                m.altura = 0.62f;
                m.especular = 0.25f;
            }
            // Letra stencil A o B pintada en el centro
            if (enLetraSitio(u, v, patron == PatronTextura::SitioBombaB)) {
                const float desgaste = clamp01(0.75f + (nFino - 0.45f) * 0.6f);
                mezclarRgb(m.r, m.g, m.b, acento.r, acento.g, acento.b, desgaste);
                m.altura = 0.58f;
                m.especular = 0.22f;
            }
            break;
        }
        case PatronTextura::Rejilla: {
            const float gx = std::fmod(u * 8.0f, 1.0f);
            const float gy = std::fmod(v * 8.0f, 1.0f);
            const bool linea = (gx < 0.09f || gy < 0.09f);
            m.r = linea ? acento.r : base.r + (nFino - 0.5f) * 0.10f;
            m.g = linea ? acento.g : base.g + (nFino - 0.5f) * 0.10f;
            m.b = linea ? acento.b : base.b + (nFino - 0.5f) * 0.10f;
            m.altura = linea ? 0.80f : 0.35f;
            m.especular = linea ? 0.65f : 0.20f;
            break;
        }
        case PatronTextura::Camuflaje: {
            const float c1 = fbmTile(u, v, 4, 3, seed + 19u);
            const float c2 = fbmTile(u + 0.37f, v + 0.61f, 6, 3, seed + 83u);
            if (c1 > 0.58f) {
                m.r = acento.r; m.g = acento.g; m.b = acento.b;
            } else if (c2 > 0.56f) {
                m.r = base.r * 0.68f; m.g = base.g * 0.70f; m.b = base.b * 0.64f;
            } else {
                m.r = base.r; m.g = base.g; m.b = base.b;
            }
            const float tela = (nMicro - 0.5f) * 0.08f;
            m.r += tela; m.g += tela; m.b += tela;
            m.altura = 0.50f + (nMicro - 0.5f) * 0.18f;
            m.especular = 0.12f;
            break;
        }
    }
    return m;
}

}  // namespace

bool patronDesdeTexto(const std::string& texto, PatronTextura& patron) {
    const std::string t = minusculasLocal(texto);
    if (t == "sandstone" || t == "arenisca" || t == "dust" || t == "arena") {
        patron = PatronTextura::Arenisca;
    } else if (t == "brick" || t == "ladrillo" || t == "bricks") {
        patron = PatronTextura::Ladrillo;
    } else if (t == "wood_crate" || t == "crate" || t == "caja" || t == "caja_madera" || t == "wood") {
        patron = PatronTextura::CajaMadera;
    } else if (t == "concrete" || t == "concreto" || t == "asphalt" || t == "asfalto" || t == "stone") {
        patron = PatronTextura::Concreto;
    } else if (t == "metal" || t == "steel" || t == "metal_cepillado" || t == "acero") {
        patron = PatronTextura::Metal;
    } else if (t == "bombsite_a" || t == "sitio_a" || t == "site_a" || t == "bombsite") {
        patron = PatronTextura::SitioBombaA;
    } else if (t == "bombsite_b" || t == "sitio_b" || t == "site_b") {
        patron = PatronTextura::SitioBombaB;
    } else if (t == "grid" || t == "rejilla") {
        patron = PatronTextura::Rejilla;
    } else if (t == "camo" || t == "camuflaje") {
        patron = PatronTextura::Camuflaje;
    } else {
        return false;
    }
    return true;
}

const char* nombrePatron(PatronTextura patron) {
    switch (patron) {
        case PatronTextura::Arenisca: return "sandstone";
        case PatronTextura::Ladrillo: return "brick";
        case PatronTextura::CajaMadera: return "wood_crate";
        case PatronTextura::Concreto: return "concrete";
        case PatronTextura::Metal: return "metal";
        case PatronTextura::SitioBombaA: return "bombsite_a";
        case PatronTextura::SitioBombaB: return "bombsite_b";
        case PatronTextura::Rejilla: return "grid";
        case PatronTextura::Camuflaje: return "camo";
    }
    return "sandstone";
}

bool crearTexturaProcedural(const fs::path& destino, int ancho, int alto, PatronTextura patron,
                            const ColorRgba& colorBase, const ColorRgba& colorAcento,
                            std::string& error, unsigned int semilla) {
    if (ancho <= 0 || alto <= 0) {
        error = "Las dimensiones de la textura deben ser positivas";
        return false;
    }
    std::vector<std::uint8_t> rgba(static_cast<std::size_t>(ancho) * static_cast<std::size_t>(alto) * 4);
    for (int y = 0; y < alto; ++y) {
        const float v = (static_cast<float>(y) + 0.5f) / static_cast<float>(alto);
        for (int x = 0; x < ancho; ++x) {
            const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(ancho);
            const MuestraPbr m = evaluarPatron(patron, u, v, colorBase, colorAcento, semilla);
            const std::size_t idx = (static_cast<std::size_t>(y) * static_cast<std::size_t>(ancho) +
                                     static_cast<std::size_t>(x)) * 4;
            rgba[idx + 0] = byte01(m.r);
            rgba[idx + 1] = byte01(m.g);
            rgba[idx + 2] = byte01(m.b);
            rgba[idx + 3] = byte01(colorBase.a);
        }
    }
    return guardarPngRgba(destino, ancho, alto, rgba.data(), error);
}

bool crearPaqueteMaterialPbr(const fs::path& rutaBaseSinExt, int ancho, int alto,
                             PatronTextura patron, const ColorRgba& colorBase,
                             const ColorRgba& colorAcento, float fuerzaNormal,
                             PaqueteMaterialPbr& salida, std::string& error,
                             unsigned int semilla) {
    if (ancho <= 0 || alto <= 0) {
        error = "Las dimensiones del material deben ser positivas";
        return false;
    }
    const std::size_t total = static_cast<std::size_t>(ancho) * static_cast<std::size_t>(alto);
    std::vector<std::uint8_t> diff(total * 4);
    std::vector<std::uint8_t> spec(total * 4);
    std::vector<std::uint8_t> norm(total * 4);
    std::vector<float> height(total, 0.5f);

    for (int y = 0; y < alto; ++y) {
        const float v = (static_cast<float>(y) + 0.5f) / static_cast<float>(alto);
        for (int x = 0; x < ancho; ++x) {
            const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(ancho);
            const MuestraPbr m = evaluarPatron(patron, u, v, colorBase, colorAcento, semilla);
            const std::size_t p = static_cast<std::size_t>(y) * static_cast<std::size_t>(ancho) +
                                  static_cast<std::size_t>(x);
            height[p] = clamp01(m.altura);
            diff[p * 4 + 0] = byte01(m.r);
            diff[p * 4 + 1] = byte01(m.g);
            diff[p * 4 + 2] = byte01(m.b);
            diff[p * 4 + 3] = 255;

            const std::uint8_t sp = byte01(m.especular);
            spec[p * 4 + 0] = sp;
            spec[p * 4 + 1] = sp;
            spec[p * 4 + 2] = sp;
            spec[p * 4 + 3] = 255;
        }
    }

    // Sobel 3x3 periodico sobre heightmap -> normal map en espacio tangente.
    const float kFuerza = std::max(0.2f, std::min(12.0f, fuerzaNormal));
    auto hAt = [&](int x, int y) {
        const int cx = ((x % ancho) + ancho) % ancho;
        const int cy = ((y % alto) + alto) % alto;
        return height[static_cast<std::size_t>(cy) * static_cast<std::size_t>(ancho) +
                      static_cast<std::size_t>(cx)];
    };
    for (int y = 0; y < alto; ++y) {
        for (int x = 0; x < ancho; ++x) {
            const float tl = hAt(x - 1, y - 1), t = hAt(x, y - 1), tr = hAt(x + 1, y - 1);
            const float l = hAt(x - 1, y), r = hAt(x + 1, y);
            const float bl = hAt(x - 1, y + 1), b = hAt(x, y + 1), br = hAt(x + 1, y + 1);
            const float gx = (tr + 2.0f * r + br) - (tl + 2.0f * l + bl);
            const float gy = (bl + 2.0f * b + br) - (tl + 2.0f * t + tr);
            float nx = -gx * kFuerza;
            float ny = gy * kFuerza;
            float nz = 1.0f;
            const float invLen = 1.0f / std::sqrt(nx * nx + ny * ny + nz * nz);
            nx *= invLen; ny *= invLen; nz *= invLen;
            const std::size_t p = (static_cast<std::size_t>(y) * static_cast<std::size_t>(ancho) +
                                   static_cast<std::size_t>(x)) * 4;
            norm[p + 0] = byte01(nx * 0.5f + 0.5f);
            norm[p + 1] = byte01(ny * 0.5f + 0.5f);
            norm[p + 2] = byte01(nz * 0.5f + 0.5f);
            norm[p + 3] = 255;
        }
    }

    const std::string baseStr = rutaBaseSinExt.string();
    salida.diffuse = fs::path(baseStr + "_diffuse.png");
    salida.normal = fs::path(baseStr + "_normal.png");
    salida.specular = fs::path(baseStr + "_specular.png");

    return guardarPngRgba(salida.diffuse, ancho, alto, diff.data(), error) &&
           guardarPngRgba(salida.normal, ancho, alto, norm.data(), error) &&
           guardarPngRgba(salida.specular, ancho, alto, spec.data(), error);
}

bool crearSkyboxCubemap(const fs::path& prefijoSinExt, int lado, const std::string& presetIn,
                        std::array<fs::path, 6>& carasSalida, std::string& error) {
    if (lado < 16 || lado > 1024) {
        error = "El tamaño de cara del skybox debe estar entre 16 y 1024";
        return false;
    }
    const std::string preset = minusculasLocal(presetIn.empty() ? "desert" : presetIn);

    float zenit[3], horizonte[3], suelo[3], solColor[3], solDir[3];
    bool estrellas = false;
    if (preset == "dusk" || preset == "atardecer") {
        zenit[0] = 0.16f; zenit[1] = 0.18f; zenit[2] = 0.36f;
        horizonte[0] = 0.92f; horizonte[1] = 0.52f; horizonte[2] = 0.28f;
        suelo[0] = 0.24f; suelo[1] = 0.17f; suelo[2] = 0.14f;
        solColor[0] = 1.0f; solColor[1] = 0.86f; solColor[2] = 0.58f;
        solDir[0] = -0.62f; solDir[1] = 0.22f; solDir[2] = -0.75f;
    } else if (preset == "night" || preset == "noche") {
        zenit[0] = 0.03f; zenit[1] = 0.05f; zenit[2] = 0.12f;
        horizonte[0] = 0.09f; horizonte[1] = 0.13f; horizonte[2] = 0.22f;
        suelo[0] = 0.04f; suelo[1] = 0.05f; suelo[2] = 0.07f;
        solColor[0] = 0.85f; solColor[1] = 0.90f; solColor[2] = 1.0f;
        solDir[0] = 0.45f; solDir[1] = 0.58f; solDir[2] = -0.68f;
        estrellas = true;
    } else if (preset == "day" || preset == "dia") {
        zenit[0] = 0.18f; zenit[1] = 0.48f; zenit[2] = 0.86f;
        horizonte[0] = 0.74f; horizonte[1] = 0.86f; horizonte[2] = 0.96f;
        suelo[0] = 0.45f; suelo[1] = 0.43f; suelo[2] = 0.38f;
        solColor[0] = 1.0f; solColor[1] = 0.98f; solColor[2] = 0.88f;
        solDir[0] = 0.48f; solDir[1] = 0.68f; solDir[2] = -0.55f;
    } else {
        // desert / desierto (cielo calido Dust2 clasico)
        zenit[0] = 0.30f; zenit[1] = 0.56f; zenit[2] = 0.84f;
        horizonte[0] = 0.88f; horizonte[1] = 0.80f; horizonte[2] = 0.66f;
        suelo[0] = 0.68f; suelo[1] = 0.58f; suelo[2] = 0.44f;
        solColor[0] = 1.0f; solColor[1] = 0.94f; solColor[2] = 0.78f;
        solDir[0] = 0.52f; solDir[1] = 0.62f; solDir[2] = -0.58f;
    }
    const float sl = std::sqrt(solDir[0] * solDir[0] + solDir[1] * solDir[1] + solDir[2] * solDir[2]);
    solDir[0] /= sl; solDir[1] /= sl; solDir[2] /= sl;

    static const char* kSufijos[6] = {"_px.png", "_nx.png", "_py.png", "_ny.png", "_pz.png", "_nz.png"};
    std::vector<std::uint8_t> rgba(static_cast<std::size_t>(lado) * static_cast<std::size_t>(lado) * 4);

    for (int cara = 0; cara < 6; ++cara) {
        for (int y = 0; y < lado; ++y) {
            const float v = ((static_cast<float>(y) + 0.5f) / static_cast<float>(lado)) * 2.0f - 1.0f;
            for (int x = 0; x < lado; ++x) {
                const float u = ((static_cast<float>(x) + 0.5f) / static_cast<float>(lado)) * 2.0f - 1.0f;
                float dx = 0.0f, dy = 0.0f, dz = 0.0f;
                // Convencion estandar OpenGL cubemap:
                switch (cara) {
                    case 0: dx =  1.0f; dy = -v;   dz = -u;   break;  // +X
                    case 1: dx = -1.0f; dy = -v;   dz =  u;   break;  // -X
                    case 2: dx =  u;    dy =  1.0f; dz =  v;  break;  // +Y
                    case 3: dx =  u;    dy = -1.0f; dz = -v;  break;  // -Y
                    case 4: dx =  u;    dy = -v;   dz =  1.0f; break; // +Z
                    case 5: dx = -u;    dy = -v;   dz = -1.0f; break; // -Z
                }
                const float inv = 1.0f / std::sqrt(dx * dx + dy * dy + dz * dz);
                dx *= inv; dy *= inv; dz *= inv;

                float r = 0.0f, g = 0.0f, b = 0.0f;
                if (dy >= 0.0f) {
                    const float t = std::pow(clamp01(dy), 0.58f);
                    r = horizonte[0] + (zenit[0] - horizonte[0]) * t;
                    g = horizonte[1] + (zenit[1] - horizonte[1]) * t;
                    b = horizonte[2] + (zenit[2] - horizonte[2]) * t;

                    // Nubes suaves proyectadas sobre el domo superior
                    if (!estrellas && dy > 0.04f) {
                        const float cu = (dx / (dy + 0.35f)) * 0.18f + 0.5f;
                        const float cv = (dz / (dy + 0.35f)) * 0.18f + 0.5f;
                        const float nube = fbmTile(cu, cv, 4, 4, 909u);
                        const float mask = clamp01((nube - 0.53f) * 3.8f) * clamp01(dy * 3.2f) * 0.55f;
                        mezclarRgb(r, g, b, 0.98f, 0.95f, 0.90f, mask);
                    }
                    if (estrellas && dy > 0.08f) {
                        const int sx = static_cast<int>(std::floor((dx + 1.0f) * 180.0f));
                        const int sz = static_cast<int>(std::floor((dz + 1.0f) * 180.0f));
                        const float h = hash2d(sx, sz, 777u);
                        if (h > 0.994f) {
                            r = 0.95f; g = 0.96f; b = 1.0f;
                        }
                    }
                } else {
                    const float t = std::pow(clamp01(-dy), 0.5f);
                    r = horizonte[0] + (suelo[0] - horizonte[0]) * t;
                    g = horizonte[1] + (suelo[1] - horizonte[1]) * t;
                    b = horizonte[2] + (suelo[2] - horizonte[2]) * t;
                }

                // Sol / Luna con halo suave
                const float dotSol = clamp01(dx * solDir[0] + dy * solDir[1] + dz * solDir[2]);
                const float halo = std::pow(dotSol, 18.0f) * 0.35f;
                const float disco = (dotSol > 0.9965f) ? 1.0f : 0.0f;
                r += solColor[0] * (halo + disco);
                g += solColor[1] * (halo + disco);
                b += solColor[2] * (halo + disco);

                const std::size_t idx = (static_cast<std::size_t>(y) * static_cast<std::size_t>(lado) +
                                         static_cast<std::size_t>(x)) * 4;
                rgba[idx + 0] = byte01(r);
                rgba[idx + 1] = byte01(g);
                rgba[idx + 2] = byte01(b);
                rgba[idx + 3] = 255;
            }
        }
        carasSalida[static_cast<std::size_t>(cara)] = fs::path(prefijoSinExt.string() + kSufijos[cara]);
        if (!guardarPngRgba(carasSalida[static_cast<std::size_t>(cara)], lado, lado, rgba.data(), error)) {
            return false;
        }
    }
    return true;
}

}  // namespace funshi::assets
