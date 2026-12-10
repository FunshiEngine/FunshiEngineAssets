/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
#include "funshi_assets/RegistroAssets.h"

#include <nlohmann/json.hpp>

#include <cstdlib>
#include <fstream>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#else
#include <unistd.h>
#endif

namespace funshi::assets {

namespace fs = std::filesystem;

namespace {

std::string envStr(const char* name) {
    const char* v = std::getenv(name);
    return v ? std::string(v) : std::string();
}

}  // namespace

fs::path resolverFunshiHome() {
    const std::string envHome = envStr("FUNSHI_HOME");
    if (!envHome.empty()) {
        std::error_code ec;
        fs::path p(envHome);
        if (!p.is_absolute()) p = fs::absolute(p, ec);
        return ec ? fs::path(envHome) : p.lexically_normal();
    }
#ifdef _WIN32
    const std::string localApp = envStr("LOCALAPPDATA");
    if (!localApp.empty()) return (fs::path(localApp) / "FunshiEngine").lexically_normal();
    const std::string appData = envStr("APPDATA");
    if (!appData.empty()) return (fs::path(appData) / "FunshiEngine").lexically_normal();
#else
    const std::string xdg = envStr("XDG_DATA_HOME");
    if (!xdg.empty()) return (fs::path(xdg) / "FunshiEngine").lexically_normal();
    const std::string home = envStr("HOME");
    if (!home.empty()) return (fs::path(home) / ".local" / "share" / "FunshiEngine").lexically_normal();
#endif
    return {};
}

fs::path rutaEjecutableActual() {
#ifdef _WIN32
    std::vector<char> buf(MAX_PATH, '\0');
    DWORD len = GetModuleFileNameA(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
    if (len > 0 && len < buf.size()) {
        return fs::path(std::string(buf.data(), len)).lexically_normal();
    }
#elif defined(__APPLE__)
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    if (size > 0) {
        std::vector<char> buf(size, '\0');
        if (_NSGetExecutablePath(buf.data(), &size) == 0) {
            std::error_code ec;
            auto p = fs::weakly_canonical(fs::path(buf.data()), ec);
            return ec ? fs::path(buf.data()) : p;
        }
    }
#else
    std::vector<char> buf(4096, '\0');
    const ssize_t len = readlink("/proc/self/exe", buf.data(), buf.size() - 1);
    if (len > 0) {
        buf[static_cast<std::size_t>(len)] = '\0';
        return fs::path(buf.data()).lexically_normal();
    }
#endif
    return {};
}

bool registrarAssetsEnEcosistema(const fs::path& ejecutable, const std::string& version,
                                 const fs::path& funshiHome, std::string& error) {
    error.clear();
    if (funshiHome.empty()) {
        error = "No se pudo resolver FUNSHI_HOME";
        return false;
    }
    std::error_code ec;
    const fs::path dirReg = funshiHome / "registry";
    fs::create_directories(dirReg, ec);
    if (ec) {
        error = "No se pudo crear " + dirReg.string() + ": " + ec.message();
        return false;
    }

    const std::string exeNorm = ejecutable.empty() ? std::string() : ejecutable.lexically_normal().string();
    nlohmann::json reg = {
        {"schemaVersion", 1},
        {"tool", "assets"},
        {"version", version},
        {"executable", exeNorm},
        {"command", exeNorm},
        {"args", nlohmann::json::array({"--serve-jsonl"})},
        {"transport", "jsonl-stdio"},
        {"dataDir", (funshiHome / "FunshiEngine-DATA").lexically_normal().string()},
        {"capabilities",
         nlohmann::json::array(
             {"pixel", "image", "texture", "material", "skybox", "mesh", "sound", "music", "terrain"})},
    };

    const fs::path destino = dirReg / "assets.json";
    const fs::path temporal = dirReg / "assets.json.tmp";
    {
        std::ofstream out(temporal, std::ios::binary | std::ios::trunc);
        if (!out) {
            error = "No se pudo escribir " + temporal.string();
            return false;
        }
        out << reg.dump(2) << '\n';
        if (!out) {
            error = "Error escribiendo " + temporal.string();
            return false;
        }
    }
    fs::rename(temporal, destino, ec);
    if (ec) {
        ec.clear();
        fs::remove(destino, ec);
        ec.clear();
        fs::rename(temporal, destino, ec);
        if (ec) {
            fs::remove(temporal, ec);
            error = "No se pudo mover " + temporal.string() + " a " + destino.string();
            return false;
        }
    }
    return true;
}

}  // namespace funshi::assets
