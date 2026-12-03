/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
// Sintetizador musical multi-instrumento a WAV PCM 16-bit (secuenciador por pasos).
#ifndef FUNSHI_ASSETS_MUSICA_ASSET_H
#define FUNSHI_ASSETS_MUSICA_ASSET_H

#include <nlohmann/json.hpp>

#include <filesystem>
#include <string>

namespace funshi::assets {

struct ResumenMusicaGenerada {
    double duracionSegundos = 0.0;
    int sampleRate = 22050;
    int pistas = 0;
    int notas = 0;
};

// Genera un archivo .wav multi-pista desde JSON:
//   bpm (default 120), bars (compases de 16 pasos), sampleRate (default 22050),
//   tracks: [{instrument, volume, pattern?, notes?:[{step, note, len, vel}]}]
// Instrumentos: kick, snare, hihat, bass, guitar, synth_lead, pad, brass, piano, bell.
bool crearMusicaWav(const std::filesystem::path& destino, const nlohmann::json& spec,
                    ResumenMusicaGenerada& resumen, std::string& error);

}  // namespace funshi::assets

namespace funshi::recursos {
using namespace funshi::assets;
}  // namespace funshi::recursos

#endif  // FUNSHI_ASSETS_MUSICA_ASSET_H
