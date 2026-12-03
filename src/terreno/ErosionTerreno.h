/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
#ifndef FUNSHI_ASSETS_EROSION_TERRENO_H
#define FUNSHI_ASSETS_EROSION_TERRENO_H

#include "funshi_assets/TerrenoAsset.h"

#include <vector>

namespace funshi::assets::terreno_detalle {

// Erosion termica por angulo de talud (Musgrave 1989) sobre grilla [0, 1].
void aplicarErosionTermica(int resolucion, int iteraciones, float anguloTalud,
                           std::vector<float>& alturas);

// Erosion hidraulica por particulas/gotas (Beyer 2015) sobre grilla [0, 1].
// Tambien acumula el caudal/erosion por celda en `flujo` (tamano resolucion^2).
void aplicarErosionHidraulica(const ParametrosGeneracionTerreno& params,
                              std::vector<float>& alturas,
                              std::vector<float>& flujo);

}  // namespace funshi::assets::terreno_detalle

#endif  // FUNSHI_ASSETS_EROSION_TERRENO_H
