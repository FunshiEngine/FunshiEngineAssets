/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
#include "funshi_assets/SonidosAsset.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <random>
#include <vector>

namespace funshi::assets {

namespace fs = std::filesystem;

namespace {

constexpr double kPi = 3.14159265358979323846;

std::string minusculas(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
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

std::uint32_t leerU32(const unsigned char* p) {
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}

std::uint16_t leerU16(const unsigned char* p) {
    return static_cast<std::uint16_t>(p[0] | (p[1] << 8));
}

double redondear(double v, double factor) { return std::round(v * factor) / factor; }

}  // namespace

bool ondaDesdeTexto(const std::string& texto, OndaSonido& onda) {
    const std::string t = minusculas(texto);
    if (t.empty() || t == "sine" || t == "seno" || t == "senoidal") onda = OndaSonido::Seno;
    else if (t == "square" || t == "cuadrada") onda = OndaSonido::Cuadrada;
    else if (t == "triangle" || t == "triangular") onda = OndaSonido::Triangular;
    else if (t == "saw" || t == "sawtooth" || t == "sierra") onda = OndaSonido::Sierra;
    else if (t == "noise" || t == "ruido") onda = OndaSonido::Ruido;
    else return false;
    return true;
}

const char* nombreOnda(OndaSonido onda) {
    switch (onda) {
        case OndaSonido::Seno: return "sine";
        case OndaSonido::Cuadrada: return "square";
        case OndaSonido::Triangular: return "triangle";
        case OndaSonido::Sierra: return "saw";
        case OndaSonido::Ruido: return "noise";
    }
    return "sine";
}

bool crearSonido(const fs::path& destino, const ParametrosSonido& p, std::string& error) {
    if (p.duracion <= 0.0 || p.frecuencia <= 0.0 || p.muestrasPorSegundo < 8000) {
        error = "la duración y la frecuencia deben ser mayores que 0";
        return false;
    }
    const auto n = static_cast<std::size_t>(p.duracion * p.muestrasPorSegundo);
    const double volumen = std::max(0.0, std::min(1.0, p.volumen));
    const double fFinal = p.frecuenciaFinal > 0.0 ? p.frecuenciaFinal : p.frecuencia;
    const std::size_t ataque = std::min<std::size_t>(n / 4, static_cast<std::size_t>(0.005 * p.muestrasPorSegundo));
    const std::size_t caida = std::min<std::size_t>(n / 2, static_cast<std::size_t>(0.03 * p.muestrasPorSegundo));
    std::mt19937 azar(1234u);  // ruido reproducible
    std::uniform_real_distribution<double> uniforme(-1.0, 1.0);
    std::vector<std::int16_t> muestras(n);
    double fase = 0.0;  // en ciclos
    for (std::size_t i = 0; i < n; ++i) {
        const double t = n > 1 ? static_cast<double>(i) / static_cast<double>(n - 1) : 0.0;
        const double f = p.frecuencia + (fFinal - p.frecuencia) * t;
        fase += f / p.muestrasPorSegundo;
        const double ciclo = fase - std::floor(fase);
        double v = 0.0;
        switch (p.onda) {
            case OndaSonido::Seno: v = std::sin(2.0 * kPi * ciclo); break;
            case OndaSonido::Cuadrada: v = ciclo < 0.5 ? 0.8 : -0.8; break;
            case OndaSonido::Triangular: v = 4.0 * std::fabs(ciclo - 0.5) - 1.0; break;
            case OndaSonido::Sierra: v = 2.0 * ciclo - 1.0; break;
            case OndaSonido::Ruido: v = uniforme(azar); break;
        }
        double env = 1.0;
        if (ataque > 0 && i < ataque) env = static_cast<double>(i) / static_cast<double>(ataque);
        if (caida > 0 && i + caida >= n) env = std::min(env, static_cast<double>(n - i) / static_cast<double>(caida));
        muestras[i] = static_cast<std::int16_t>(std::lround(v * env * volumen * 32767.0));
    }
    std::error_code ec;
    if (destino.has_parent_path()) fs::create_directories(destino.parent_path(), ec);
    std::ofstream f(destino, std::ios::binary | std::ios::trunc);
    if (!f) {
        error = "no se pudo escribir " + destino.string();
        return false;
    }
    const auto bytesDatos = static_cast<std::uint32_t>(n * 2);
    f.write("RIFF", 4);
    escribirU32(f, 36 + bytesDatos);
    f.write("WAVE", 4);
    f.write("fmt ", 4);
    escribirU32(f, 16);
    escribirU16(f, 1);  // PCM
    escribirU16(f, 1);  // mono
    escribirU32(f, static_cast<std::uint32_t>(p.muestrasPorSegundo));
    escribirU32(f, static_cast<std::uint32_t>(p.muestrasPorSegundo * 2));
    escribirU16(f, 2);
    escribirU16(f, 16);
    f.write("data", 4);
    escribirU32(f, bytesDatos);
    for (std::int16_t m : muestras) escribirU16(f, static_cast<std::uint16_t>(m));
    if (!f) {
        error = "no se pudo escribir " + destino.string();
        return false;
    }
    return true;
}

nlohmann::json describirSonido(const fs::path& archivo, std::string& error) {
    std::string ext = minusculas(archivo.extension().string());
    if (!ext.empty() && ext[0] == '.') ext.erase(0, 1);
    if (ext != "wav") return {{"format", ext}};
    std::ifstream entrada(archivo, std::ios::binary);
    std::vector<unsigned char> b((std::istreambuf_iterator<char>(entrada)), std::istreambuf_iterator<char>());
    if (b.size() < 12 || std::memcmp(b.data(), "RIFF", 4) != 0 || std::memcmp(b.data() + 8, "WAVE", 4) != 0) {
        error = "no es un WAV válido (falta la cabecera RIFF/WAVE)";
        return nullptr;
    }
    int formato = 0, canales = 0, bits = 0;
    std::uint32_t frecuencia = 0;
    const unsigned char* datos = nullptr;
    std::size_t largoDatos = 0;
    for (std::size_t pos = 12; pos + 8 <= b.size();) {
        const std::uint32_t largo = leerU32(&b[pos + 4]);
        const std::size_t ini = pos + 8;
        const std::size_t disponible = std::min<std::size_t>(largo, b.size() - ini);
        if (std::memcmp(&b[pos], "fmt ", 4) == 0 && disponible >= 16) {
            formato = leerU16(&b[ini]);
            canales = leerU16(&b[ini + 2]);
            frecuencia = leerU32(&b[ini + 4]);
            bits = leerU16(&b[ini + 14]);
        } else if (std::memcmp(&b[pos], "data", 4) == 0) {
            datos = &b[ini];
            largoDatos = disponible;
        }
        pos = ini + largo + (largo & 1u);
    }
    if (canales <= 0 || frecuencia == 0 || bits <= 0 || !datos) {
        error = "WAV sin bloque fmt o data";
        return nullptr;
    }
    const std::size_t bytesPorCuadro = static_cast<std::size_t>(canales) * static_cast<std::size_t>(bits / 8);
    const std::size_t cuadros = bytesPorCuadro ? largoDatos / bytesPorCuadro : 0;
    nlohmann::json out = {{"format", "wav"},
                          {"sampleRate", frecuencia},
                          {"channels", canales},
                          {"bitsPerSample", bits},
                          {"durationSeconds", redondear(static_cast<double>(cuadros) / frecuencia, 1000.0)}};
    if (formato != 1 || (bits != 16 && bits != 8)) return out;  // solo PCM de 8/16 bits se analiza

    // Amplitud del primer canal: pico, RMS y envolvente en 20 tramos.
    const auto muestra = [&](std::size_t i) {
        const unsigned char* p = datos + i * bytesPorCuadro;
        return bits == 16 ? static_cast<std::int16_t>(leerU16(p)) / 32768.0 : (static_cast<int>(p[0]) - 128) / 128.0;
    };
    double pico = 0.0, suma2 = 0.0;
    constexpr int kTramos = 20;
    double picoTramo[kTramos] = {};
    for (std::size_t i = 0; i < cuadros; ++i) {
        const double v = std::fabs(muestra(i));
        pico = std::max(pico, v);
        suma2 += v * v;
        const auto t = static_cast<std::size_t>(static_cast<double>(i) * kTramos / static_cast<double>(cuadros));
        picoTramo[std::min<std::size_t>(t, kTramos - 1)] = std::max(picoTramo[std::min<std::size_t>(t, kTramos - 1)], v);
    }
    std::string envolvente;
    for (double v : picoTramo) envolvente += static_cast<char>('0' + std::min(9, static_cast<int>(v * 9.999)));
    out["peak"] = redondear(pico, 100.0);
    out["rms"] = redondear(cuadros ? std::sqrt(suma2 / static_cast<double>(cuadros)) : 0.0, 100.0);
    out["silent"] = pico < 0.01;
    out["envelope"] = envolvente;
    return out;
}

}  // namespace funshi::assets
