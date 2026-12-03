/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
#include "funshi_assets/MusicaAsset.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace funshi::assets {

namespace fs = std::filesystem;

namespace {

constexpr double kPi = 3.14159265358979323846;

enum class Instrumento {
    Kick,
    Snare,
    HiHat,
    Bass,
    Guitar,
    SynthLead,
    Pad,
    Brass,
    Piano,
    Bell,
};

std::string minusculasLocal(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

bool instrumentoDesdeTexto(const std::string& tIn, Instrumento& out) {
    const std::string t = minusculasLocal(tIn);
    if (t == "kick" || t == "bombo") out = Instrumento::Kick;
    else if (t == "snare" || t == "caja") out = Instrumento::Snare;
    else if (t == "hihat" || t == "hat" || t == "platillo") out = Instrumento::HiHat;
    else if (t == "bass" || t == "bajo") out = Instrumento::Bass;
    else if (t == "guitar" || t == "guitarra") out = Instrumento::Guitar;
    else if (t == "synth_lead" || t == "lead" || t == "synth") out = Instrumento::SynthLead;
    else if (t == "pad" || t == "strings" || t == "cuerdas") out = Instrumento::Pad;
    else if (t == "brass" || t == "metales" || t == "horn") out = Instrumento::Brass;
    else if (t == "piano" || t == "keys") out = Instrumento::Piano;
    else if (t == "bell" || t == "campana" || t == "pluck") out = Instrumento::Bell;
    else return false;
    return true;
}

// Parsea nota tipo "C4", "F#2", "Bb3" o numero MIDI (60 = C4) a frecuencia en Hz.
double notaAFrecuencia(const nlohmann::json& j) {
    if (j.is_number()) {
        const double midi = j.get<double>();
        if (midi <= 0.0) return 110.0;
        return 440.0 * std::pow(2.0, (midi - 69.0) / 12.0);
    }
    if (!j.is_string()) return 220.0;
    const std::string s = j.get<std::string>();
    if (s.empty()) return 220.0;
    const char letra = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
    int semi = 0;
    switch (letra) {
        case 'C': semi = 0; break;
        case 'D': semi = 2; break;
        case 'E': semi = 4; break;
        case 'F': semi = 5; break;
        case 'G': semi = 7; break;
        case 'A': semi = 9; break;
        case 'B': semi = 11; break;
        default: return 220.0;
    }
    std::size_t pos = 1;
    if (pos < s.size() && (s[pos] == '#' || s[pos] == 'b' || s[pos] == 'B')) {
        semi += (s[pos] == '#') ? 1 : -1;
        ++pos;
    }
    int octava = 4;
    if (pos < s.size()) {
        try { octava = std::stoi(s.substr(pos)); } catch (...) { octava = 4; }
    }
    const int midi = (octava + 1) * 12 + semi;
    return 440.0 * std::pow(2.0, (static_cast<double>(midi) - 69.0) / 12.0);
}

double hashRuido(std::uint32_t n) {
    n = (n ^ 61u) ^ (n >> 16);
    n *= 9u;
    n = n ^ (n >> 4);
    n *= 0x27d4eb2du;
    n = n ^ (n >> 15);
    return (static_cast<double>(n & 0xFFFFu) / 32767.5) - 1.0;
}

double envAdsr(double t, double dur, double a, double d, double s, double r) {
    if (t < 0.0 || t > dur + r) return 0.0;
    if (t < a) return (a > 1e-5) ? (t / a) : 1.0;
    if (t < a + d) {
        const double k = (d > 1e-5) ? ((t - a) / d) : 1.0;
        return 1.0 + (s - 1.0) * k;
    }
    if (t <= dur) return s;
    const double k = (r > 1e-5) ? ((t - dur) / r) : 1.0;
    return s * std::max(0.0, 1.0 - k);
}

void mezclarNota(std::vector<double>& mix, int sr, Instrumento inst, double startSec,
                 double durSec, double freq, double amp) {
    double relSec = 0.08;
    switch (inst) {
        case Instrumento::Kick:      durSec = 0.28; relSec = 0.05; break;
        case Instrumento::Snare:     durSec = 0.18; relSec = 0.04; break;
        case Instrumento::HiHat:     durSec = 0.07; relSec = 0.02; break;
        case Instrumento::Pad:       relSec = 0.35; break;
        case Instrumento::Piano:     relSec = 0.25; break;
        case Instrumento::Bell:      relSec = 0.45; break;
        case Instrumento::Guitar:    relSec = 0.12; break;
        case Instrumento::Brass:     relSec = 0.14; break;
        default:                     relSec = 0.10; break;
    }

    const std::size_t iIni = static_cast<std::size_t>(std::max(0.0, startSec * sr));
    const std::size_t nSmp = static_cast<std::size_t>((durSec + relSec) * sr);
    const std::size_t total = mix.size();
    double lpState = 0.0;
    double fase1 = 0.0;
    double fase2 = 0.0;

    for (std::size_t k = 0; k < nSmp; ++k) {
        const std::size_t idx = (iIni + k) % total;  // wrap limpio para loops sin cortes!
        const double t = static_cast<double>(k) / static_cast<double>(sr);
        double muestra = 0.0;

        switch (inst) {
            case Instrumento::Kick: {
                const double f = 44.0 + 125.0 * std::exp(-t * 28.0);
                fase1 += f / sr;
                const double cuerpo = std::sin(2.0 * kPi * fase1);
                const double click = hashRuido(static_cast<std::uint32_t>(k + 19u)) * std::exp(-t * 180.0) * 0.35;
                muestra = (cuerpo + click) * std::exp(-t * 11.5);
                break;
            }
            case Instrumento::Snare: {
                const double f = 195.0 * std::exp(-t * 14.0) + 115.0;
                fase1 += f / sr;
                const double tono = std::sin(2.0 * kPi * fase1) * std::exp(-t * 22.0) * 0.55;
                const double ruido = hashRuido(static_cast<std::uint32_t>(k * 3u + 71u));
                lpState += 0.38 * (ruido - lpState);
                muestra = tono + (ruido - lpState * 0.35) * std::exp(-t * 15.0) * 0.85;
                break;
            }
            case Instrumento::HiHat: {
                const double r = hashRuido(static_cast<std::uint32_t>(k * 7u + 313u));
                lpState += 0.25 * (r - lpState);
                const double hp = r - lpState;
                muestra = hp * std::exp(-t * 48.0) * 0.65;
                break;
            }
            case Instrumento::Bass: {
                fase1 += freq / sr;
                fase2 += (freq * 0.5) / sr;
                const double saw = 2.0 * (fase1 - std::floor(fase1)) - 1.0;
                const double sub = std::sin(2.0 * kPi * fase2);
                const double crudo = saw * 0.55 + sub * 0.65;
                lpState += 0.16 * (crudo - lpState);
                muestra = lpState * envAdsr(t, durSec, 0.008, 0.08, 0.72, relSec);
                break;
            }
            case Instrumento::Guitar: {
                // Guitarra electrica tactica: sierra + pulso con overdrive suave y decaimiento natural
                fase1 += freq / sr;
                fase2 += (freq * 1.004) / sr;
                const double c1 = fase1 - std::floor(fase1);
                const double c2 = fase2 - std::floor(fase2);
                const double raw = (2.0 * c1 - 1.0) * 0.6 + ((c2 < 0.35) ? 0.5 : -0.5) +
                                   0.35 * std::sin(2.0 * kPi * fase1 * 2.0);
                const double dist = std::tanh(raw * 2.4);
                lpState += 0.28 * (dist - lpState);
                const double pick = std::exp(-t * 3.8);
                muestra = lpState * envAdsr(t, durSec, 0.004, 0.12, 0.62, relSec) * (0.45 + 0.55 * pick);
                break;
            }
            case Instrumento::SynthLead: {
                const double vib = 1.0 + 0.004 * std::sin(2.0 * kPi * 5.5 * t);
                fase1 += (freq * vib) / sr;
                fase2 += (freq * 1.006 * vib) / sr;
                const double s1 = 2.0 * (fase1 - std::floor(fase1)) - 1.0;
                const double s2 = 2.0 * (fase2 - std::floor(fase2)) - 1.0;
                const double crudo = 0.5 * (s1 + s2);
                lpState += 0.32 * (crudo - lpState);
                muestra = lpState * envAdsr(t, durSec, 0.012, 0.10, 0.75, relSec);
                break;
            }
            case Instrumento::Pad: {
                fase1 += freq / sr;
                fase2 += (freq * 1.005) / sr;
                const double tri1 = 4.0 * std::fabs((fase1 - std::floor(fase1)) - 0.5) - 1.0;
                const double sin2 = std::sin(2.0 * kPi * fase2);
                const double sinOct = std::sin(2.0 * kPi * fase1 * 2.0) * 0.25;
                const double crudo = tri1 * 0.45 + sin2 * 0.55 + sinOct;
                lpState += 0.14 * (crudo - lpState);
                muestra = lpState * envAdsr(t, durSec, 0.18, 0.20, 0.80, relSec);
                break;
            }
            case Instrumento::Brass: {
                fase1 += freq / sr;
                const double saw = 2.0 * (fase1 - std::floor(fase1)) - 1.0;
                const double s2 = std::sin(2.0 * kPi * fase1 * 2.0);
                const double crudo = saw * 0.7 + s2 * 0.35;
                const double cut = 0.08 + 0.28 * std::min(1.0, t / 0.12);
                lpState += cut * (crudo - lpState);
                muestra = std::tanh(lpState * 1.4) * envAdsr(t, durSec, 0.055, 0.12, 0.82, relSec);
                break;
            }
            case Instrumento::Piano: {
                fase1 += freq / sr;
                const double h1 = std::sin(2.0 * kPi * fase1);
                const double h2 = 0.45 * std::sin(4.0 * kPi * fase1) * std::exp(-t * 3.5);
                const double h3 = 0.20 * std::sin(6.0 * kPi * fase1) * std::exp(-t * 6.5);
                muestra = (h1 + h2 + h3) * std::exp(-t * 2.4) * envAdsr(t, durSec, 0.004, 0.15, 0.65, relSec);
                break;
            }
            case Instrumento::Bell: {
                // Sintesis FM simple para campana / melodia tactica brillante
                fase1 += freq / sr;
                const double mod = std::sin(2.0 * kPi * fase1 * 2.756) * (2.2 * std::exp(-t * 5.0));
                muestra = std::sin(2.0 * kPi * fase1 + mod) * std::exp(-t * 3.2) *
                          envAdsr(t, durSec, 0.003, 0.12, 0.55, relSec);
                break;
            }
        }
        mix[idx] += muestra * amp;
    }
}

void escribirU32(std::ofstream& f, std::uint32_t v) {
    const unsigned char b[4] = {static_cast<unsigned char>(v), static_cast<unsigned char>(v >> 8),
                                static_cast<unsigned char>(v >> 16), static_cast<unsigned char>(v >> 24)};
    f.write(reinterpret_cast<const char*>(b), 4);
}
void escribirU16(std::ofstream& f, std::uint16_t v) {
    const unsigned char b[2] = {static_cast<unsigned char>(v), static_cast<unsigned char>(v >> 8)};
    f.write(reinterpret_cast<const char*>(b), 2);
}

}  // namespace

bool crearMusicaWav(const fs::path& destino, const nlohmann::json& spec,
                    ResumenMusicaGenerada& resumen, std::string& error) {
    if (!spec.contains("tracks") || !spec["tracks"].is_array() || spec["tracks"].empty()) {
        error = "tracks (array no vacío de pistas) es requerido";
        return false;
    }

    const double bpm = std::clamp(spec.value("bpm", 120.0), 40.0, 240.0);
    const int sr = std::clamp(spec.value("sampleRate", 22050), 11025, 44100);
    const double segPorPaso = 60.0 / (bpm * 4.0);  // 1 paso = semicorchea (1/16)

    int pasosTotales = spec.value("bars", 0) * 16;
    if (pasosTotales <= 0) {
        for (const auto& tr : spec["tracks"]) {
            if (!tr.is_object()) continue;
            if (tr.contains("pattern") && tr["pattern"].is_string()) {
                pasosTotales = std::max(pasosTotales, static_cast<int>(tr["pattern"].get<std::string>().size()));
            }
            if (tr.contains("notes") && tr["notes"].is_array()) {
                for (const auto& n : tr["notes"]) {
                    if (!n.is_object()) continue;
                    const int st = n.value("step", 0);
                    const int ln = std::max(1, n.value("len", 2));
                    pasosTotales = std::max(pasosTotales, st + ln);
                }
            }
        }
        // Redondear al multiplo de 16 superior para bucles perfectos
        pasosTotales = std::max(16, ((pasosTotales + 15) / 16) * 16);
    }
    const double duracionTotal = std::min(90.0, pasosTotales * segPorPaso);
    const std::size_t nMuestras = static_cast<std::size_t>(std::ceil(duracionTotal * sr));
    std::vector<double> mix(nMuestras, 0.0);

    int pistasCount = 0;
    int notasCount = 0;
    for (const auto& tr : spec["tracks"]) {
        if (!tr.is_object()) continue;
        Instrumento inst = Instrumento::SynthLead;
        const std::string instStr = tr.value("instrument", std::string("synth_lead"));
        if (!instrumentoDesdeTexto(instStr, inst)) {
            error = "Instrumento no soportado: " + instStr +
                    " (usa kick, snare, hihat, bass, guitar, synth_lead, pad, brass, piano o bell)";
            return false;
        }
        const double volPista = std::clamp(tr.value("volume", 0.55), 0.0, 1.5);
        ++pistasCount;

        if (tr.contains("pattern") && tr["pattern"].is_string()) {
            const std::string pat = tr["pattern"].get<std::string>();
            if (!pat.empty()) {
                for (int s = 0; s < pasosTotales; ++s) {
                    const char ch = pat[static_cast<std::size_t>(s) % pat.size()];
                    if (ch == 'x' || ch == 'X' || ch == 'o' || ch == 'O' || ch == '1') {
                        const double vel = (ch == 'X' || ch == 'O') ? 1.0 : 0.72;
                        mezclarNota(mix, sr, inst, s * segPorPaso, segPorPaso, 110.0, volPista * vel);
                        ++notasCount;
                    }
                }
            }
        }
        if (tr.contains("notes") && tr["notes"].is_array()) {
            const int repeatEvery = tr.value("repeatSteps", 0);
            for (const auto& n : tr["notes"]) {
                if (!n.is_object()) continue;
                const int stBase = n.value("step", 0);
                const double lenPasos = std::max(0.25, n.value("len", 2.0));
                const double vel = std::clamp(n.value("vel", 0.85), 0.05, 1.2);
                const double freq = n.contains("note") ? notaAFrecuencia(n["note"]) : 220.0;
                if (repeatEvery > 0) {
                    for (int off = 0; stBase + off < pasosTotales; off += repeatEvery) {
                        mezclarNota(mix, sr, inst, (stBase + off) * segPorPaso, lenPasos * segPorPaso,
                                    freq, volPista * vel);
                        ++notasCount;
                    }
                } else {
                    mezclarNota(mix, sr, inst, stBase * segPorPaso, lenPasos * segPorPaso,
                                freq, volPista * vel);
                    ++notasCount;
                }
            }
        }
    }

    // Normalizacion + soft-clipping suave para volumen constante sin distorsion dura
    double pico = 0.001;
    for (double v : mix) pico = std::max(pico, std::fabs(v));
    const double escala = (pico > 0.92) ? (0.92 / pico) : 1.0;

    std::error_code ec;
    if (destino.has_parent_path()) fs::create_directories(destino.parent_path(), ec);
    std::ofstream f(destino, std::ios::binary | std::ios::trunc);
    if (!f) {
        error = "No se pudo abrir " + destino.string() + " para escribir la música WAV";
        return false;
    }
    const auto bytesDatos = static_cast<std::uint32_t>(nMuestras * 2);
    f.write("RIFF", 4);
    escribirU32(f, 36 + bytesDatos);
    f.write("WAVE", 4);
    f.write("fmt ", 4);
    escribirU32(f, 16);
    escribirU16(f, 1);
    escribirU16(f, 1);
    escribirU32(f, static_cast<std::uint32_t>(sr));
    escribirU32(f, static_cast<std::uint32_t>(sr * 2));
    escribirU16(f, 2);
    escribirU16(f, 16);
    f.write("data", 4);
    escribirU32(f, bytesDatos);
    for (double v : mix) {
        const double s = std::tanh(v * escala * 1.15) * 0.94;
        const auto pcm = static_cast<std::int16_t>(std::lround(std::clamp(s, -1.0, 1.0) * 32767.0));
        escribirU16(f, static_cast<std::uint16_t>(pcm));
    }
    if (!f) {
        error = "Error escribiendo " + destino.string();
        return false;
    }

    resumen.duracionSegundos = duracionTotal;
    resumen.sampleRate = sr;
    resumen.pistas = pistasCount;
    resumen.notas = notasCount;
    return true;
}

}  // namespace funshi::assets
