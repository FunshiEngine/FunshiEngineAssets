/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
// Sonidos de assets: generar efectos simples en WAV (tonos, barridos, ruido)
// y describir un WAV en texto (duracion, formato, volumen y su envolvente).
#ifndef FUNSHI_ASSETS_SONIDOS_ASSET_H
#define FUNSHI_ASSETS_SONIDOS_ASSET_H

#include <nlohmann/json.hpp>

#include <filesystem>
#include <string>

namespace funshi::assets {

enum class OndaSonido { Seno, Cuadrada, Triangular, Sierra, Ruido };

// "sine"/"seno", "square"/"cuadrada", "triangle"/"triangular", "saw"/"sierra",
// "noise"/"ruido"; false si no la reconoce.
bool ondaDesdeTexto(const std::string& texto, OndaSonido& onda);
const char* nombreOnda(OndaSonido onda);

struct ParametrosSonido {
    OndaSonido onda = OndaSonido::Seno;
    double frecuencia = 440.0;     // Hz al empezar
    double frecuenciaFinal = 0.0;  // Hz al terminar (barrido); 0 = sin barrido
    double duracion = 0.2;         // segundos
    double volumen = 0.6;          // 0..1
    int muestrasPorSegundo = 22050;
};

// Escribe un WAV PCM de 16 bits mono. Lleva ataque y caida cortos para que
// no haga clic al empezar ni al terminar.
bool crearSonido(const std::filesystem::path& destino, const ParametrosSonido& p, std::string& error);

// Describe un WAV PCM: {format, sampleRate, channels, bitsPerSample,
// durationSeconds, peak, rms, silent, envelope}. La envolvente son 20 digitos
// (0 = silencio, 9 = volumen maximo) a lo largo del sonido. Otros formatos
// (ogg, mp3, flac) devuelven solo {format}.
nlohmann::json describirSonido(const std::filesystem::path& archivo, std::string& error);

}  // namespace funshi::assets

namespace funshi::recursos {
using namespace funshi::assets;
}  // namespace funshi::recursos

#endif  // FUNSHI_ASSETS_SONIDOS_ASSET_H
