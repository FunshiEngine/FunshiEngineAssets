/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
#include "terreno/RuidoTerreno.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>

namespace funshi::assets::terreno_detalle {

namespace {

constexpr float kPi = 3.14159265358979323846f;

std::uint32_t hash2D(int x, int y, std::uint32_t seed) {
    std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u +
                      static_cast<std::uint32_t>(y) * 668265263u + seed * 1442695041u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

inline float fade(float t) {
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

inline float lerp(float a, float b, float t) {
    return a + (b - a) * t;
}

float gradDot(int ix, int iy, float dx, float dy, std::uint32_t seed) {
    const std::uint32_t h = hash2D(ix, iy, seed);
    const float angulo = static_cast<float>(h & 0xFFFFu) * (2.0f * kPi / 65536.0f);
    return std::cos(angulo) * dx + std::sin(angulo) * dy;
}

// Ruido gradiente 2D en [-1, 1] con interpolacion quintica.
float ruidoGradiente2D(float x, float y, std::uint32_t seed) {
    const int x0 = static_cast<int>(std::floor(x));
    const int y0 = static_cast<int>(std::floor(y));
    const int x1 = x0 + 1;
    const int y1 = y0 + 1;

    const float fx = x - static_cast<float>(x0);
    const float fy = y - static_cast<float>(y0);
    const float u = fade(fx);
    const float v = fade(fy);

    const float n00 = gradDot(x0, y0, fx, fy, seed);
    const float n10 = gradDot(x1, y0, fx - 1.0f, fy, seed);
    const float n01 = gradDot(x0, y1, fx, fy - 1.0f, seed);
    const float n11 = gradDot(x1, y1, fx - 1.0f, fy - 1.0f, seed);

    return lerp(lerp(n00, n10, u), lerp(n01, n11, u), v);
}

// Fractional Brownian Motion en [0, 1].
float fbm2D(float x, float y, int octavas, float lacunaridad, float persistencia, std::uint32_t seed) {
    float suma = 0.0f;
    float amp = 1.0f;
    float freq = 1.0f;
    float norm = 0.0f;
    for (int i = 0; i < octavas; ++i) {
        const float n = ruidoGradiente2D(x * freq, y * freq, seed + static_cast<std::uint32_t>(i) * 1013u);
        suma += (0.5f + 0.5f * n) * amp;
        norm += amp;
        amp *= persistencia;
        freq *= lacunaridad;
    }
    return norm > 0.0f ? (suma / norm) : 0.5f;
}

// Ridged Multifractal inspirado en Musgrave (1989) en [0, 1].
float ridgedMultifractal2D(float x, float y, int octavas, float lacunaridad, float persistencia,
                          std::uint32_t seed) {
    float suma = 0.0f;
    float amp = 1.0f;
    float freq = 1.0f;
    float peso = 1.0f;
    float norm = 0.0f;
    for (int i = 0; i < octavas; ++i) {
        const float n = ruidoGradiente2D(x * freq, y * freq, seed + static_cast<std::uint32_t>(i) * 2027u);
        float senal = 1.0f - std::fabs(n);
        senal = std::clamp(senal, 0.0f, 1.0f);
        senal *= senal;
        senal *= peso;
        peso = std::clamp(senal * 1.85f, 0.15f, 1.0f);
        suma += senal * amp;
        norm += amp;
        amp *= persistencia;
        freq *= lacunaridad;
    }
    return norm > 0.0f ? std::clamp(suma / norm, 0.0f, 1.0f) : 0.0f;
}

std::string minusculas(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

}  // namespace

void generarAlturasBase(const ParametrosGeneracionTerreno& params, std::vector<float>& alturas) {
    const int res = params.resolucion;
    alturas.assign(static_cast<std::size_t>(res) * static_cast<std::size_t>(res), 0.0f);

    const std::string preset = minusculas(params.preset);
    if (preset == "plano" || preset == "flat") {
        std::fill(alturas.begin(), alturas.end(), 0.25f);
        return;
    }

    const int octavas = std::clamp(params.octavas, 1, 12);
    const float freq = std::max(0.05f, params.frecuencia);
    const float lac = std::clamp(params.lacunaridad, 1.1f, 4.0f);
    const float pers = std::clamp(params.persistencia, 0.1f, 0.95f);
    const float ridgedMix = std::clamp(params.mezclaRidged, 0.0f, 1.0f);
    const float warp = std::clamp(params.fuerzaWarp, 0.0f, 3.0f);
    const bool esVolcan = (preset == "volcan" || preset == "volcano");
    const bool esDesierto = (preset == "desierto" || preset == "desert");

    const std::uint32_t seedBase = static_cast<std::uint32_t>(params.semilla);
    const float invRes = 1.0f / static_cast<float>(res - 1);

    float minH = 1e9f;
    float maxH = -1e9f;

    for (int z = 0; z < res; ++z) {
        const float vz = static_cast<float>(z) * invRes;
        for (int x = 0; x < res; ++x) {
            const float vx = static_cast<float>(x) * invRes;

            float sx = vx * freq;
            float sz = vz * freq;

            // Domain Warping (Quilez): deforma las coordenadas antes de evaluar el relieve.
            if (warp > 0.001f) {
                const float wx = fbm2D(sx + 5.2f, sz + 1.3f, std::min(4, octavas), lac, pers, seedBase + 17u) * 2.0f - 1.0f;
                const float wz = fbm2D(sx - 2.8f, sz + 7.9f, std::min(4, octavas), lac, pers, seedBase + 53u) * 2.0f - 1.0f;
                sx += wx * warp;
                sz += wz * warp;
            }

            const float baseFbm = fbm2D(sx, sz, octavas, lac, pers, seedBase);
            const float baseRidged = ridgedMultifractal2D(sx, sz, octavas, lac, pers, seedBase + 997u);
            float h = lerp(baseFbm, baseRidged, ridgedMix);

            if (esDesierto) {
                // Dunas onduladas orientadas con micro-ruido encima.
                const float onda = 0.5f + 0.5f * std::sin((sx * 2.6f + baseFbm * 2.2f) * kPi);
                h = lerp(h, std::pow(onda, 1.25f) * 0.65f + baseFbm * 0.35f, 0.65f);
            } else if (esVolcan) {
                const float dx = (vx - 0.5f) * 2.0f;
                const float dz = (vz - 0.5f) * 2.0f;
                const float r = std::sqrt(dx * dx + dz * dz);
                const float cono = std::clamp(1.0f - r * 1.05f, 0.0f, 1.0f);
                const float caldera = (r < 0.24f) ? (1.0f - r / 0.24f) * 0.55f : 0.0f;
                h = std::clamp(std::pow(cono, 1.45f) * 0.85f + h * 0.28f - caldera, 0.0f, 1.0f);
            }

            if (params.mascaraIsla) {
                const float dx = (vx - 0.5f) * 2.0f;
                const float dz = (vz - 0.5f) * 2.0f;
                const float r = std::sqrt(dx * dx + dz * dz);
                const float caida = std::clamp(1.0f - std::pow(r, 2.2f), 0.0f, 1.0f);
                h *= caida;
            }

            if (params.terrazas > 1) {
                const float n = static_cast<float>(params.terrazas);
                const float escalon = std::floor(h * n) / n;
                const float frac = h * n - std::floor(h * n);
                const float suave = frac * frac * (3.0f - 2.0f * frac);
                h = lerp(escalon, escalon + (1.0f / n) * suave, 0.35f);
            }

            alturas[static_cast<std::size_t>(z) * static_cast<std::size_t>(res) + static_cast<std::size_t>(x)] = h;
            minH = std::min(minH, h);
            maxH = std::max(maxH, h);
        }
    }

    // Normaliza a [0, 1] conservando pisos bajos en mascaras de isla/volcan.
    const float rango = maxH - minH;
    if (rango > 1e-5f) {
        const float piso = (params.mascaraIsla || esVolcan) ? 0.0f : minH;
        const float denom = std::max(1e-5f, maxH - piso);
        for (float& h : alturas) {
            h = std::clamp((h - piso) / denom, 0.0f, 1.0f);
        }
    }
}

}  // namespace funshi::assets::terreno_detalle
