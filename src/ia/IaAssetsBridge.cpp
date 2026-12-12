/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
#include "funshi_assets/IaAssetsBridge.h"
#include "funshi_assets/RegistroAssets.h"

#include <array>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace funshi::assets {

namespace fs = std::filesystem;

#if defined(FUNSHI_ASSETS_WITH_AI) && !defined(_WIN32)
namespace {

// Escribir en un pipe cuyo lector ya cerro manda SIGPIPE, y por defecto esa
// senal mata al proceso que llama (FunshiAssets, la CLI o el motor). Mientras
// dura la escritura se bloquea SIGPIPE en este hilo para recibir EPIPE en su
// lugar, se descarta la senal que haya quedado pendiente por esa escritura y
// se restaura la mascara. No se toca la disposicion global de la senal, asi
// que el resto del programa no nota el cambio.
class SigpipeBloqueada {
public:
    SigpipeBloqueada() {
        sigemptyset(&sigpipe_);
        sigaddset(&sigpipe_, SIGPIPE);
        sigset_t pendientes;
        sigemptyset(&pendientes);
        sigpending(&pendientes);
        pendienteAntes_ = sigismember(&pendientes, SIGPIPE) == 1;
        pthread_sigmask(SIG_BLOCK, &sigpipe_, &mascaraPrevia_);
    }

    ~SigpipeBloqueada() {
        if (!pendienteAntes_) {
            sigset_t pendientes;
            sigemptyset(&pendientes);
            sigpending(&pendientes);
            if (sigismember(&pendientes, SIGPIPE) == 1) {
                int senal = 0;
                sigwait(&sigpipe_, &senal);
            }
        }
        pthread_sigmask(SIG_SETMASK, &mascaraPrevia_, nullptr);
    }

    SigpipeBloqueada(const SigpipeBloqueada&) = delete;
    SigpipeBloqueada& operator=(const SigpipeBloqueada&) = delete;

private:
    sigset_t sigpipe_{};
    sigset_t mascaraPrevia_{};
    bool pendienteAntes_ = false;
};

// Escribe todo el buffer. Devuelve false si el worker cerro su entrada (EPIPE)
// o si la escritura falla por otro motivo.
bool escribirTodo(int fd, const std::string& datos) {
    SigpipeBloqueada bloqueo;
    std::size_t enviado = 0;
    while (enviado < datos.size()) {
        const ssize_t n = write(fd, datos.data() + enviado, datos.size() - enviado);
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        enviado += static_cast<std::size_t>(n);
    }
    return true;
}

}  // namespace
#endif

bool soporteIaHabilitado() {
#ifdef FUNSHI_ASSETS_WITH_AI
    return true;
#else
    return false;
#endif
}

bool descubrirWorkerAi(const fs::path& funshiHome, RegistroWorkerAi& salida, std::string& error) {
    error.clear();
    salida = {};
    if (funshiHome.empty()) {
        error = "No se pudo resolver FUNSHI_HOME.";
        return false;
    }
    const fs::path regFile = funshiHome / "registry" / "ai.json";
    std::error_code ec;
    if (!fs::is_regular_file(regFile, ec)) {
        error = "No existe " + regFile.string() + ". Ejecuta FunshiEngineAI al menos una vez.";
        return false;
    }
    std::ifstream ifs(regFile, std::ios::binary);
    if (!ifs) {
        error = "No se pudo abrir " + regFile.string();
        return false;
    }
    const auto j = nlohmann::json::parse(ifs, nullptr, false);
    if (j.is_discarded() || !j.is_object()) {
        error = "registry/ai.json no contiene JSON valido.";
        return false;
    }
    salida.version = j.value("version", std::string());
    salida.executable = j.value("executable", std::string());
    salida.command = j.value("command", salida.executable);
    salida.transport = j.value("transport", std::string());
    if (j.contains("args") && j["args"].is_array()) {
        for (const auto& a : j["args"]) {
            if (a.is_string()) salida.args.push_back(a.get<std::string>());
        }
    }
    if (j.contains("capabilities") && j["capabilities"].is_array()) {
        for (const auto& c : j["capabilities"]) {
            if (c.is_string()) salida.capabilities.push_back(c.get<std::string>());
        }
    }
    if (salida.command.empty() || !fs::is_regular_file(fs::path(salida.command), ec)) {
        error = "El ejecutable de FunshiEngineAI en registry/ai.json no existe en disco.";
        return false;
    }
    if (salida.transport != "jsonl-stdio") {
        error = "registry/ai.json no anuncia transporte jsonl-stdio (--asset-worker).";
        return false;
    }
    return true;
}

nlohmann::json invocarWorkerAiJsonl(const RegistroWorkerAi& worker,
                                    const std::string& comando,
                                    const nlohmann::json& args,
                                    std::string& error) {
    error.clear();
#ifndef FUNSHI_ASSETS_WITH_AI
    (void)worker;
    (void)comando;
    (void)args;
    error = "FunshiEngineAssets fue compilado con FUNSHI_ASSETS_ENABLE_AI=OFF.";
    return nullptr;
#else
    nlohmann::json req = {
        {"id", 1},
        {"command", comando},
        {"args", args.is_object() ? args : nlohmann::json::object()},
    };
    const std::string reqLine = req.dump() + "\n";
    std::string respLine;

#ifdef _WIN32
    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    HANDLE inR = nullptr, inW = nullptr, outR = nullptr, outW = nullptr;
    if (!CreatePipe(&inR, &inW, &sa, 0) || !CreatePipe(&outR, &outW, &sa, 0)) {
        if (inR) CloseHandle(inR);
        if (inW) CloseHandle(inW);
        if (outR) CloseHandle(outR);
        if (outW) CloseHandle(outW);
        error = "No se pudieron crear pipes para FunshiEngineAI.";
        return nullptr;
    }
    SetHandleInformation(inW, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(outR, HANDLE_FLAG_INHERIT, 0);
    std::string cmdLine = "\"" + worker.command + "\"";
    for (const auto& a : worker.args) cmdLine += " \"" + a + "\"";

    STARTUPINFOA si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = inR;
    si.hStdOutput = outW;
    si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessA(nullptr, cmdLine.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                        nullptr, nullptr, &si, &pi)) {
        CloseHandle(inR); CloseHandle(inW); CloseHandle(outR); CloseHandle(outW);
        error = "No se pudo lanzar FunshiEngineAI --asset-worker.";
        return nullptr;
    }
    CloseHandle(inR);
    CloseHandle(outW);
    CloseHandle(pi.hThread);

    DWORD written = 0;
    const bool pedidoEnviado =
        WriteFile(inW, reqLine.data(), static_cast<DWORD>(reqLine.size()), &written, nullptr) &&
        written == reqLine.size();
    CloseHandle(inW);

    char ch = 0;
    DWORD nRead = 0;
    while (ReadFile(outR, &ch, 1, &nRead, nullptr) && nRead == 1) {
        if (ch == '\n') break;
        if (ch != '\r') respLine.push_back(ch);
    }
    CloseHandle(outR);
    WaitForSingleObject(pi.hProcess, 5000);
    CloseHandle(pi.hProcess);
#else
    int inPipe[2] = {-1, -1};
    int outPipe[2] = {-1, -1};
    if (pipe(inPipe) != 0 || pipe(outPipe) != 0) {
        if (inPipe[0] >= 0) { close(inPipe[0]); close(inPipe[1]); }
        error = "No se pudieron crear pipes para FunshiEngineAI.";
        return nullptr;
    }
    const pid_t pid = fork();
    if (pid < 0) {
        close(inPipe[0]); close(inPipe[1]); close(outPipe[0]); close(outPipe[1]);
        error = "No se pudo bifurcar proceso para FunshiEngineAI.";
        return nullptr;
    }
    if (pid == 0) {
        dup2(inPipe[0], STDIN_FILENO);
        dup2(outPipe[1], STDOUT_FILENO);
        const int devNull = open("/dev/null", O_WRONLY);
        if (devNull >= 0) { dup2(devNull, STDERR_FILENO); close(devNull); }
        close(inPipe[0]); close(inPipe[1]); close(outPipe[0]); close(outPipe[1]);
        std::vector<char*> argv;
        argv.push_back(const_cast<char*>(worker.command.c_str()));
        for (const auto& a : worker.args) argv.push_back(const_cast<char*>(a.c_str()));
        argv.push_back(nullptr);
        execvp(worker.command.c_str(), argv.data());
        _exit(127);
    }
    close(inPipe[0]);
    close(outPipe[1]);
    const bool pedidoEnviado = escribirTodo(inPipe[1], reqLine);
    close(inPipe[1]);

    FILE* outFile = fdopen(outPipe[0], "r");
    if (outFile) {
        std::array<char, 4096> buf{};
        while (std::fgets(buf.data(), static_cast<int>(buf.size()), outFile) != nullptr) {
            respLine.append(buf.data());
            if (!respLine.empty() && respLine.back() == '\n') {
                respLine.pop_back();
                if (!respLine.empty() && respLine.back() == '\r') respLine.pop_back();
                break;
            }
        }
        std::fclose(outFile);
    } else {
        close(outPipe[0]);
    }
    int status = 0;
    waitpid(pid, &status, 0);
#endif

    if (respLine.empty()) {
        error = pedidoEnviado
                    ? "FunshiEngineAI --asset-worker no devolvio respuesta JSONL."
                    : "FunshiEngineAI --asset-worker se cerro o cerro la entrada antes de leer la solicitud.";
        return nullptr;
    }
    const auto parsed = nlohmann::json::parse(respLine, nullptr, false);
    if (parsed.is_discarded() || !parsed.is_object()) {
        error = "Respuesta JSONL invalida de FunshiEngineAI: " + respLine;
        return nullptr;
    }
    if (!parsed.value("ok", false)) {
        if (parsed.contains("error") && parsed["error"].is_object()) {
            error = parsed["error"].value("message", respLine);
        } else {
            error = respLine;
        }
        return nullptr;
    }
    return parsed.contains("result") ? parsed["result"] : nlohmann::json::object();
#endif
}

nlohmann::json generarPixelArtConIa(const fs::path& destinoPng, const nlohmann::json& spec,
                                    std::string& error) {
    error.clear();
    if (!soporteIaHabilitado()) {
        error = "FunshiEngineAssets fue compilado con FUNSHI_ASSETS_ENABLE_AI=OFF. "
                "Usa los comandos deterministas (pixel.render, pixel.quantize, pixel.tileset) "
                "o recompila con -DFUNSHI_ASSETS_ENABLE_AI=ON.";
        return nullptr;
    }
    RegistroWorkerAi worker;
    if (!descubrirWorkerAi(resolverFunshiHome(), worker, error)) {
        return nullptr;
    }
    const std::string mode = spec.value("mode", std::string("agent"));
    const std::string cmd = (mode == "diffusion") ? "pixel.generate_diffusion"
                          : (mode == "hybrid")    ? "pixel.generate_hybrid"
                                                  : "pixel.generate_agent";
    nlohmann::json reqArgs = spec.is_object() ? spec : nlohmann::json::object();
    reqArgs["output"] = destinoPng.string();
    return invocarWorkerAiJsonl(worker, cmd, reqArgs, error);
}

}  // namespace funshi::assets
