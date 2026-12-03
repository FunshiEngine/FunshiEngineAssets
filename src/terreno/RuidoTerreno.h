/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
#ifndef FUNSHI_ASSETS_RUIDO_TERRENO_H
#define FUNSHI_ASSETS_RUIDO_TERRENO_H

#include "funshi_assets/TerrenoAsset.h"

#include <vector>

namespace funshi::assets::terreno_detalle {

// Genera un mapa de alturas normalizado en [0, 1] (tamano resolucion * resolucion)
// usando ruido gradiente 2D, fBm, Ridged Multifractal (Musgrave 1989) y Domain Warping.
void generarAlturasBase(const ParametrosGeneracionTerreno& params, std::vector<float>& alturas);

}  // namespace funshi::assets::terreno_detalle

#endif  // FUNSHI_ASSETS_RUIDO_TERRENO_H
