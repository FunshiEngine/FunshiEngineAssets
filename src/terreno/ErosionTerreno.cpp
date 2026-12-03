/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
#include "terreno/ErosionTerreno.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

namespace funshi::assets::terreno_detalle {

namespace {

struct PesoPincel {
    int dx = 0;
    int dz = 0;
    float peso = 0.0f;
};

std::vector<PesoPincel> construirPincelErosion(int radio) {
    const int r = std::clamp(radio, 1, 8);
    std::vector<PesoPincel> pincel;
    float suma = 0.0f;
    for (int dz = -r; dz <= r; ++dz) {
        for (int dx = -r; dx <= r; ++dx) {
            const float dist = std::sqrt(static_cast<float>(dx * dx + dz * dz));
            if (dist < static_cast<float>(r)) {
                const float w = 1.0f - dist / static_cast<float>(r);
                pincel.push_back({dx, dz, w});
                suma += w;
            }
        }
    }
    if (suma > 0.0f) {
        for (auto& p : pincel) p.peso /= suma;
    }
    return pincel;
}

struct MuestraAlturaGradiente {
    float altura = 0.0f;
    float gx = 0.0f;
    float gz = 0.0f;
};

MuestraAlturaGradiente muestrearAlturaYGradiente(const std::vector<float>& alturas, int res,
                                                 float posX, float posZ) {
    const int coordX = std::clamp(static_cast<int>(posX), 0, res - 2);
    const int coordZ = std::clamp(static_cast<int>(posZ), 0, res - 2);
    const float u = std::clamp(posX - static_cast<float>(coordX), 0.0f, 1.0f);
    const float v = std::clamp(posZ - static_cast<float>(coordZ), 0.0f, 1.0f);

    const std::size_t idx00 = static_cast<std::size_t>(coordZ) * static_cast<std::size_t>(res) +
                              static_cast<std::size_t>(coordX);
    const float h00 = alturas[idx00];
    const float h10 = alturas[idx00 + 1];
    const float h01 = alturas[idx00 + static_cast<std::size_t>(res)];
    const float h11 = alturas[idx00 + static_cast<std::size_t>(res) + 1];

    MuestraAlturaGradiente out;
    out.gx = (h10 - h00) * (1.0f - v) + (h11 - h01) * v;
    out.gz = (h01 - h00) * (1.0f - u) + (h11 - h10) * u;
    out.altura = h00 * (1.0f - u) * (1.0f - v) + h10 * u * (1.0f - v) +
                 h01 * (1.0f - u) * v + h11 * u * v;
    return out;
}

}  // namespace

void aplicarErosionTermica(int resolucion, int iteraciones, float anguloTalud,
                           std::vector<float>& alturas) {
    if (resolucion < 3 || iteraciones <= 0) return;

    // Umbral de talud escalado a la resolucion de la grilla (Musgrave 1989).
    const float talud = std::max(1e-4f, anguloTalud / static_cast<float>(resolucion - 1));
    const float factorTransferencia = 0.45f;

    static constexpr int kDx[8] = {-1, 0, 1, -1, 1, -1, 0, 1};
    static constexpr int kDz[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
    static constexpr float kDist[8] = {1.4142135f, 1.0f, 1.4142135f, 1.0f,
                                       1.0f, 1.4142135f, 1.0f, 1.4142135f};

    std::vector<float> delta(alturas.size(), 0.0f);

    for (int it = 0; it < iteraciones; ++it) {
        std::fill(delta.begin(), delta.end(), 0.0f);
        for (int z = 1; z < resolucion - 1; ++z) {
            for (int x = 1; x < resolucion - 1; ++x) {
                const std::size_t idx = static_cast<std::size_t>(z) * static_cast<std::size_t>(resolucion) +
                                        static_cast<std::size_t>(x);
                const float h = alturas[idx];

                float sumaExceso = 0.0f;
                float maxDif = 0.0f;
                float excesos[8] = {};
                for (int k = 0; k < 8; ++k) {
                    const std::size_t nIdx = static_cast<std::size_t>(z + kDz[k]) * static_cast<std::size_t>(resolucion) +
                                             static_cast<std::size_t>(x + kDx[k]);
                    const float dif = (h - alturas[nIdx]) / kDist[k];
                    if (dif > talud) {
                        const float ex = dif - talud;
                        excesos[k] = ex;
                        sumaExceso += ex;
                        maxDif = std::max(maxDif, dif);
                    }
                }
                if (sumaExceso <= 0.0f) continue;

                const float mover = factorTransferencia * (maxDif - talud) * 0.5f;
                delta[idx] -= mover;
                for (int k = 0; k < 8; ++k) {
                    if (excesos[k] <= 0.0f) continue;
                    const std::size_t nIdx = static_cast<std::size_t>(z + kDz[k]) * static_cast<std::size_t>(resolucion) +
                                             static_cast<std::size_t>(x + kDx[k]);
                    delta[nIdx] += mover * (excesos[k] / sumaExceso);
                }
            }
        }
        for (std::size_t i = 0; i < alturas.size(); ++i) {
            alturas[i] = std::clamp(alturas[i] + delta[i], 0.0f, 1.0f);
        }
    }
}

void aplicarErosionHidraulica(const ParametrosGeneracionTerreno& params,
                              std::vector<float>& alturas,
                              std::vector<float>& flujo) {
    const int res = params.resolucion;
    flujo.assign(alturas.size(), 0.0f);
    if (res < 5 || params.gotasHidraulicas <= 0) return;

    const auto pincel = construirPincelErosion(params.radioErosion);
    const float inercia = std::clamp(params.inerciaGota, 0.0f, 0.98f);
    const float capFactor = std::max(0.1f, params.capacidadSedimento);
    const float velErosion = std::clamp(params.velocidadErosion, 0.01f, 1.0f);
    const float velDeposito = std::clamp(params.velocidadDeposito, 0.01f, 1.0f);
    const float evaporacion = std::clamp(params.evaporacion, 0.001f, 0.5f);
    const int pasosMax = std::clamp(params.pasosMaxGota, 4, 256);
    const float gravedad = 4.0f;
    const float minPendienteCapacidad = 0.01f;

    std::mt19937 rng(params.semilla ^ 0x9E3779B9u);
    std::uniform_real_distribution<float> distCoord(1.0f, static_cast<float>(res - 2));

    for (int g = 0; g < params.gotasHidraulicas; ++g) {
        float posX = distCoord(rng);
        float posZ = distCoord(rng);
        float dirX = 0.0f;
        float dirZ = 0.0f;
        float velocidad = 1.0f;
        float agua = 1.0f;
        float sedimento = 0.0f;

        for (int paso = 0; paso < pasosMax; ++paso) {
            const int nodoX = static_cast<int>(posX);
            const int nodoZ = static_cast<int>(posZ);
            if (nodoX < 1 || nodoX >= res - 2 || nodoZ < 1 || nodoZ >= res - 2) break;

            const float cellU = posX - static_cast<float>(nodoX);
            const float cellV = posZ - static_cast<float>(nodoZ);
            const auto muestra = muestrearAlturaYGradiente(alturas, res, posX, posZ);

            // Direccion con inercia (Beyer 2015).
            dirX = dirX * inercia - muestra.gx * (1.0f - inercia);
            dirZ = dirZ * inercia - muestra.gz * (1.0f - inercia);
            const float len = std::sqrt(dirX * dirX + dirZ * dirZ);
            if (len < 1e-6f) {
                const float ang = distCoord(rng) * 6.2831853f;
                dirX = std::cos(ang);
                dirZ = std::sin(ang);
            } else {
                dirX /= len;
                dirZ /= len;
            }

            const float nuevoX = posX + dirX;
            const float nuevoZ = posZ + dirZ;
            if (nuevoX < 1.0f || nuevoX >= static_cast<float>(res - 2) ||
                nuevoZ < 1.0f || nuevoZ >= static_cast<float>(res - 2)) {
                break;
            }

            const float nuevaAltura = muestrearAlturaYGradiente(alturas, res, nuevoX, nuevoZ).altura;
            const float deltaAltura = nuevaAltura - muestra.altura;

            const float capacidad = std::max(-deltaAltura, minPendienteCapacidad) * velocidad * agua * capFactor;
            const std::size_t idxBase = static_cast<std::size_t>(nodoZ) * static_cast<std::size_t>(res) +
                                        static_cast<std::size_t>(nodoX);
            flujo[idxBase] += agua * 0.25f;

            if (sedimento > capacidad || deltaAltura > 0.0f) {
                const float aDepositar = (deltaAltura > 0.0f)
                                             ? std::min(deltaAltura, sedimento)
                                             : (sedimento - capacidad) * velDeposito;
                sedimento -= aDepositar;

                alturas[idxBase] = std::clamp(alturas[idxBase] + aDepositar * (1.0f - cellU) * (1.0f - cellV), 0.0f, 1.0f);
                alturas[idxBase + 1] = std::clamp(alturas[idxBase + 1] + aDepositar * cellU * (1.0f - cellV), 0.0f, 1.0f);
                alturas[idxBase + static_cast<std::size_t>(res)] =
                    std::clamp(alturas[idxBase + static_cast<std::size_t>(res)] + aDepositar * (1.0f - cellU) * cellV, 0.0f, 1.0f);
                alturas[idxBase + static_cast<std::size_t>(res) + 1] =
                    std::clamp(alturas[idxBase + static_cast<std::size_t>(res) + 1] + aDepositar * cellU * cellV, 0.0f, 1.0f);
            } else {
                const float aErosionar = std::min((capacidad - sedimento) * velErosion, -deltaAltura);
                for (const auto& p : pincel) {
                    const int px = nodoX + p.dx;
                    const int pz = nodoZ + p.dz;
                    if (px <= 0 || px >= res - 1 || pz <= 0 || pz >= res - 1) continue;
                    const std::size_t pIdx = static_cast<std::size_t>(pz) * static_cast<std::size_t>(res) +
                                             static_cast<std::size_t>(px);
                    const float quitado = std::min(alturas[pIdx], aErosionar * p.peso);
                    alturas[pIdx] -= quitado;
                    sedimento += quitado;
                    flujo[pIdx] += quitado * 8.0f;
                }
            }

            velocidad = std::sqrt(std::max(0.01f, velocidad * velocidad + std::max(0.0f, -deltaAltura) * gravedad));
            agua *= (1.0f - evaporacion);
            posX = nuevoX;
            posZ = nuevoZ;
            if (agua < 0.01f) break;
        }
    }
}

}  // namespace funshi::assets::terreno_detalle
