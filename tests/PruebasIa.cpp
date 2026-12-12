/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
// Pruebas del puente opcional hacia FunshiEngineAI (`src/ia/IaAssetsBridge.cpp`).
//
// Uso: funshi-assets-ia-tests <ruta a funshi-assets-fake-ai-worker>
//
// Con FUNSHI_ASSETS_ENABLE_AI=OFF se comprueba que el puente falle con un mensaje
// claro; con ON se lanza el worker falso como proceso real (pipes + fork/exec o
// CreateProcess) y se revisa la ida y vuelta del JSONL.
#include "Comun.h"

#include "funshi_assets/FunshiAssets.h"

#include <string>

#ifndef _WIN32
#include <pthread.h>
#include <signal.h>
#endif

namespace {

namespace fs = std::filesystem;
namespace assets = funshi::assets;
using funshi::assets::pruebas::check;

bool contiene(const std::string& texto, const std::string& parte) {
    return texto.find(parte) != std::string::npos;
}

void escribirRegistroAi(const fs::path& home, const nlohmann::json& registro) {
    fs::create_directories(home / "registry");
    funshi::assets::pruebas::escribirArchivo(home / "registry" / "ai.json", registro.dump(2));
}

nlohmann::json registroValido(const fs::path& worker) {
    return {
        {"schemaVersion", 1},
        {"tool", "ai"},
        {"version", "1.2.0"},
        {"executable", worker.string()},
        {"command", worker.string()},
        {"args", {"--asset-worker"}},
        {"transport", "jsonl-stdio"},
        {"capabilities", {"pixel.agent", "pixel.diffusion", "pixel.hybrid"}},
    };
}

void probarSoporte() {
#ifdef FUNSHI_ASSETS_WITH_AI
    check(assets::soporteIaHabilitado(), "soporteIaHabilitado es true con FUNSHI_ASSETS_ENABLE_AI=ON");
#else
    check(!assets::soporteIaHabilitado(), "soporteIaHabilitado es false con FUNSHI_ASSETS_ENABLE_AI=OFF");
#endif
}

void probarDescubrimiento(const fs::path& worker) {
    funshi::assets::pruebas::CarpetaTemporal tmp("funshi_assets_ia_desc");
    std::string error;
    assets::RegistroWorkerAi reg;

    check(!assets::descubrirWorkerAi(fs::path(), reg, error) && contiene(error, "FUNSHI_HOME"),
          "descubrirWorkerAi rechaza un FUNSHI_HOME vacio");

    const fs::path sinRegistro = tmp.ruta / "sin_registro";
    fs::create_directories(sinRegistro);
    check(!assets::descubrirWorkerAi(sinRegistro, reg, error) && contiene(error, "ai.json"),
          "descubrirWorkerAi avisa cuando falta registry/ai.json");

    const fs::path roto = tmp.ruta / "roto";
    fs::create_directories(roto / "registry");
    funshi::assets::pruebas::escribirArchivo(roto / "registry" / "ai.json", "{ esto no es json");
    check(!assets::descubrirWorkerAi(roto, reg, error) && contiene(error, "JSON"),
          "descubrirWorkerAi rechaza un ai.json que no es JSON");

    const fs::path noObjeto = tmp.ruta / "no_objeto";
    fs::create_directories(noObjeto / "registry");
    funshi::assets::pruebas::escribirArchivo(noObjeto / "registry" / "ai.json", "[1, 2, 3]");
    check(!assets::descubrirWorkerAi(noObjeto, reg, error),
          "descubrirWorkerAi rechaza un ai.json que no es un objeto");

    const fs::path sinExe = tmp.ruta / "sin_exe";
    auto regSinExe = registroValido(worker);
    regSinExe["executable"] = (tmp.ruta / "no_existe" / "FunshiEngineAI").string();
    regSinExe["command"] = regSinExe["executable"];
    escribirRegistroAi(sinExe, regSinExe);
    check(!assets::descubrirWorkerAi(sinExe, reg, error) && contiene(error, "no existe"),
          "descubrirWorkerAi rechaza un ejecutable que no esta en disco");

    const fs::path otroTransporte = tmp.ruta / "http";
    auto regHttp = registroValido(worker);
    regHttp["transport"] = "http";
    escribirRegistroAi(otroTransporte, regHttp);
    check(!assets::descubrirWorkerAi(otroTransporte, reg, error) && contiene(error, "jsonl-stdio"),
          "descubrirWorkerAi exige transporte jsonl-stdio");

    const fs::path valido = tmp.ruta / "valido";
    escribirRegistroAi(valido, registroValido(worker));
    const bool ok = assets::descubrirWorkerAi(valido, reg, error);
    check(ok && error.empty(), "descubrirWorkerAi acepta un registry/ai.json valido");
    check(reg.version == "1.2.0" && reg.transport == "jsonl-stdio" && reg.command == worker.string(),
          "descubrirWorkerAi lee version, transporte y comando");
    check(reg.args.size() == 1 && reg.args[0] == "--asset-worker" && reg.capabilities.size() == 3,
          "descubrirWorkerAi lee args (--asset-worker) y capabilities");

    // Sin 'command' se usa 'executable'; los valores que no son texto se ignoran.
    const fs::path soloExe = tmp.ruta / "solo_exe";
    auto regSoloExe = registroValido(worker);
    regSoloExe.erase("command");
    regSoloExe["args"] = {"--asset-worker", 7, nullptr};
    escribirRegistroAi(soloExe, regSoloExe);
    check(assets::descubrirWorkerAi(soloExe, reg, error) && reg.command == worker.string() &&
              reg.args.size() == 1,
          "descubrirWorkerAi usa 'executable' si falta 'command' e ignora args que no son texto");
}

#ifdef FUNSHI_ASSETS_WITH_AI

void probarInvocacion(const fs::path& worker) {
    funshi::assets::pruebas::CarpetaTemporal tmp("funshi_assets_ia_inv");
    std::string error;
    assets::RegistroWorkerAi reg;
    escribirRegistroAi(tmp.ruta, registroValido(worker));
    if (!assets::descubrirWorkerAi(tmp.ruta, reg, error)) {
        check(false, "no se pudo descubrir el worker falso: " + error);
        return;
    }

    auto res = assets::invocarWorkerAiJsonl(reg, "pixel.generate_agent", {{"prompt", "gato"}, {"size", 16}}, error);
    check(!res.is_null() && error.empty(), "invocarWorkerAiJsonl recibe la respuesta del worker");
    if (!res.is_null()) {
        check(res.value("command", "") == "pixel.generate_agent", "el worker recibe el comando pedido");
        check(res["args"].value("prompt", "") == "gato" && res["args"].value("size", 0) == 16,
              "el worker recibe los args tal cual");
        check(res.value("requestId", 0) == 1, "la solicitud JSONL lleva id 1");
        check(res["argv"].size() == 1 && res["argv"][0] == "--asset-worker",
              "el worker se lanza con los args de registry/ai.json");
    }

    res = assets::invocarWorkerAiJsonl(reg, "echo", nlohmann::json::array({1, 2}), error);
    check(!res.is_null() && res["args"].is_object() && res["args"].empty(),
          "args que no son objeto se envian como objeto vacio");

    res = assets::invocarWorkerAiJsonl(reg, "fail", nlohmann::json::object(), error);
    check(res.is_null() && error == "fallo simulado", "un ok:false del worker se devuelve como error con su mensaje");

    res = assets::invocarWorkerAiJsonl(reg, "garbage", nlohmann::json::object(), error);
    check(res.is_null() && contiene(error, "invalida"), "una respuesta que no es JSON se reporta como error");

    res = assets::invocarWorkerAiJsonl(reg, "silent", nlohmann::json::object(), error);
    check(res.is_null() && contiene(error, "no devolvio"), "un worker que no responde se reporta como error");

    // Un worker que se cierra sin leer la solicitud. La solicitud es mas
    // grande que el buffer del pipe, asi la escritura siempre encuentra el
    // pipe cerrado. En Linux eso mandaba SIGPIPE y mataba al proceso que
    // llama (este mismo ejecutable) en lugar de devolver un error.
    const nlohmann::json pedidoGrande = {{"relleno", std::string(1 << 20, 'x')}};
    assets::RegistroWorkerAi cerrado = reg;
    cerrado.args = {"--cerrar-sin-leer"};
    res = assets::invocarWorkerAiJsonl(cerrado, "pixel.generate_agent", pedidoGrande, error);
    check(res.is_null() && contiene(error, "cerro la entrada"),
          "un worker que se cierra sin leer la solicitud se reporta como error");

    // Lo mismo cuando el ejecutable no se puede lanzar.
    assets::RegistroWorkerAi inexistente = reg;
    inexistente.command = (tmp.ruta / "no-existe-el-worker").string();
    res = assets::invocarWorkerAiJsonl(inexistente, "pixel.generate_agent", pedidoGrande, error);
    check(res.is_null() && !error.empty(), "un worker que no se puede lanzar se reporta como error");

#ifndef _WIN32
    // El puente no deja SIGPIPE bloqueada ni pendiente en el hilo que llama.
    sigset_t mascara;
    sigemptyset(&mascara);
    pthread_sigmask(SIG_BLOCK, nullptr, &mascara);
    sigset_t pendientes;
    sigemptyset(&pendientes);
    sigpending(&pendientes);
    check(!sigismember(&mascara, SIGPIPE) && !sigismember(&pendientes, SIGPIPE),
          "despues de un pipe cerrado SIGPIPE queda como estaba en el hilo que llama");
#endif
}

void probarGeneracion(const fs::path& worker) {
    funshi::assets::pruebas::CarpetaTemporal tmp("funshi_assets_ia_gen");
    const fs::path home = tmp.ruta / "home";
    escribirRegistroAi(home, registroValido(worker));
    funshi::assets::pruebas::fijarEntorno("FUNSHI_HOME", home.string());

    const fs::path destino = tmp.ruta / "sprite.png";
    std::string error;
    const struct {
        const char* modo;
        const char* comando;
    } casos[] = {
        {nullptr, "pixel.generate_agent"},
        {"agent", "pixel.generate_agent"},
        {"diffusion", "pixel.generate_diffusion"},
        {"hybrid", "pixel.generate_hybrid"},
        {"desconocido", "pixel.generate_agent"},
    };
    for (const auto& caso : casos) {
        nlohmann::json spec = {{"prompt", "espada"}, {"size", 32}};
        if (caso.modo) spec["mode"] = caso.modo;
        const auto res = assets::generarPixelArtConIa(destino, spec, error);
        const std::string modo = caso.modo ? caso.modo : "(sin mode)";
        check(!res.is_null() && res.value("command", "") == caso.comando,
              "generarPixelArtConIa con mode " + modo + " usa " + caso.comando);
        if (!res.is_null()) {
            check(res["args"].value("output", "") == destino.string() &&
                      res["args"].value("prompt", "") == "espada",
                  "generarPixelArtConIa agrega 'output' y conserva la spec (" + modo + ")");
        }
    }

    const fs::path homeVacio = tmp.ruta / "home_vacio";
    fs::create_directories(homeVacio);
    funshi::assets::pruebas::fijarEntorno("FUNSHI_HOME", homeVacio.string());
    const auto res = assets::generarPixelArtConIa(destino, {{"prompt", "x"}}, error);
    check(res.is_null() && contiene(error, "ai.json"),
          "generarPixelArtConIa avisa cuando FunshiEngineAI no esta registrado");
    funshi::assets::pruebas::borrarEntorno("FUNSHI_HOME");
}

#else

void probarSinIa(const fs::path& worker) {
    funshi::assets::pruebas::CarpetaTemporal tmp("funshi_assets_ia_off");
    std::string error;
    assets::RegistroWorkerAi reg;
    escribirRegistroAi(tmp.ruta, registroValido(worker));
    check(assets::descubrirWorkerAi(tmp.ruta, reg, error),
          "descubrirWorkerAi funciona aunque la IA este deshabilitada");

    auto res = assets::invocarWorkerAiJsonl(reg, "pixel.generate_agent", nlohmann::json::object(), error);
    check(res.is_null() && contiene(error, "FUNSHI_ASSETS_ENABLE_AI=OFF"),
          "invocarWorkerAiJsonl falla con mensaje claro sin IA");

    funshi::assets::pruebas::fijarEntorno("FUNSHI_HOME", tmp.ruta.string());
    res = assets::generarPixelArtConIa(tmp.ruta / "sprite.png", {{"prompt", "x"}}, error);
    check(res.is_null() && contiene(error, "FUNSHI_ASSETS_ENABLE_AI=OFF") && contiene(error, "pixel.render"),
          "generarPixelArtConIa sin IA sugiere los comandos deterministas");
    funshi::assets::pruebas::borrarEntorno("FUNSHI_HOME");
}

#endif

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Uso: funshi-assets-ia-tests <ruta a funshi-assets-fake-ai-worker>\n";
        return 2;
    }
    const fs::path worker = fs::absolute(argv[1]);
    if (!fs::is_regular_file(worker)) {
        std::cerr << "No existe el worker falso: " << worker.string() << "\n";
        return 2;
    }

    probarSoporte();
    probarDescubrimiento(worker);
#ifdef FUNSHI_ASSETS_WITH_AI
    probarInvocacion(worker);
    probarGeneracion(worker);
#else
    probarSinIa(worker);
#endif
    return funshi::assets::pruebas::terminar("puente IA");
}
