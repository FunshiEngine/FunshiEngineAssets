/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
// Pruebas de punta a punta del CLI standalone: lanzan el binario `FunshiAssets`
// como lo haria un usuario o la CLI del ecosistema y revisan el contrato JSON,
// los codigos de salida, `--serve-jsonl` y el registro en FUNSHI_HOME.
//
// Uso: funshi-assets-cli-tests <ruta a FunshiAssets> <version esperada>
#include "Comun.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <string>
#include <vector>

namespace {

namespace fs = std::filesystem;
namespace pr = funshi::assets::pruebas;
using pr::check;
using pr::comillas;

struct Resultado {
    int codigo = -1;
    std::string salida;
    nlohmann::json json;  // null si la salida no es JSON
};

struct Cli {
    fs::path binario;
    fs::path tmp;
    int contador = 0;

    fs::path archivoNuevo(const std::string& nombre) { return tmp / (std::to_string(++contador) + "_" + nombre); }

    // Ejecuta `FunshiAssets <argumentos>` con stdin opcional y captura stdout.
    Resultado correr(const std::string& argumentos, const std::string* entrada = nullptr) {
        const fs::path out = archivoNuevo("stdout.txt");
        std::string orden = comillas(binario) + (argumentos.empty() ? "" : " " + argumentos);
        if (entrada) {
            const fs::path in = archivoNuevo("stdin.txt");
            pr::escribirArchivo(in, *entrada);
            orden += " < " + comillas(in);
        }
        orden += " > " + comillas(out);
        Resultado r;
        r.codigo = pr::ejecutar(orden);
        r.salida = pr::leerArchivo(out);
        r.json = nlohmann::json::parse(r.salida, nullptr, false);
        if (r.json.is_discarded()) r.json = nullptr;
        return r;
    }

    Resultado solicitud(const nlohmann::json& pedido) {
        const std::string texto = pedido.dump();
        return correr("--request", &texto);
    }
};

bool esError(const Resultado& r, const std::string& codigo) {
    return r.json.is_object() && r.json.value("ok", true) == false && r.json.contains("error") &&
           r.json["error"].value("code", "") == codigo && !r.json["error"].value("message", "").empty();
}

bool esOk(const Resultado& r) {
    return r.codigo == 0 && r.json.is_object() && r.json.value("ok", false) && r.json.contains("result");
}

std::vector<std::string> lineas(const std::string& texto) {
    std::vector<std::string> res;
    std::istringstream in(texto);
    std::string l;
    while (std::getline(in, l)) {
        // La salida de --request en Windows sale en modo texto (\r\n).
        if (!l.empty() && l.back() == '\r') l.pop_back();
        if (!l.empty()) res.push_back(l);
    }
    return res;
}

void probarArgumentos(Cli& cli, const std::string& version) {
    auto r = cli.correr("");
    check(r.codigo == 0 && r.salida.find("Uso:") != std::string::npos, "sin argumentos imprime el uso y sale con 0");

    r = cli.correr("--help");
    check(r.codigo == 0 && r.salida.find("--serve-jsonl") != std::string::npos, "--help lista --serve-jsonl");

    r = cli.correr("--version");
    check(r.codigo == 0 && r.salida.find("FunshiAssets " + version) != std::string::npos,
          "--version imprime la version de CMake (" + version + ")");

    r = cli.correr("--no-existe");
    check(r.codigo == 2 && esError(r, "invalid_args"), "un argumento desconocido devuelve invalid_args y 2");

    r = cli.correr("--request-file");
    check(r.codigo == 2 && esError(r, "invalid_request"), "--request-file sin ruta devuelve invalid_request y 2");

    r = cli.correr("--request-file " + comillas(cli.tmp / "no_existe.json"));
    check(r.codigo == 1 && esError(r, "file_not_found"), "--request-file con archivo inexistente devuelve 1");

    const fs::path pedido = cli.archivoNuevo("pedido.json");
    pr::escribirArchivo(pedido, R"({"command":"version"})");
    r = cli.correr("--request-file " + comillas(pedido));
    check(esOk(r) && r.json["result"].value("version", "") == version &&
              r.json["result"].value("name", "") == "FunshiEngineAssets",
          "--request-file con 'version' responde nombre y version");
}

void probarContrato(Cli& cli, const std::string& version) {
    auto r = cli.solicitud({{"command", "version"}});
    check(esOk(r) && r.json["result"].value("version", "") == version, "--request por stdin responde 'version'");

    const std::string roto = "{ esto no es json";
    r = cli.correr("--request", &roto);
    check(r.codigo == 2 && esError(r, "invalid_json"), "JSON roto por stdin devuelve invalid_json y 2");

    r = cli.solicitud({{"args", nlohmann::json::object()}});
    check(r.codigo == 2 && esError(r, "invalid_request"), "una solicitud sin 'command' devuelve invalid_request");

    r = cli.solicitud({{"command", "no.existe"}, {"args", {{"output", (cli.tmp / "x").string()}}}});
    check(r.codigo == 2 && esError(r, "unknown_command"), "un comando desconocido devuelve unknown_command");

    r = cli.solicitud({{"command", "image.create"}, {"args", nlohmann::json::object()}});
    check(r.codigo == 2 && esError(r, "invalid_request"), "image.create sin 'output' devuelve invalid_request");

    r = cli.solicitud({{"command", "help"}});
    bool listaCompleta = esOk(r) && r.json["result"]["commands"].is_array();
    if (listaCompleta) {
        const auto& cmds = r.json["result"]["commands"];
        for (const char* c : {"image.create", "pixel.render", "sound.create", "terrain.generate", "version"}) {
            if (std::find(cmds.begin(), cmds.end(), c) == cmds.end()) listaCompleta = false;
        }
    }
    check(listaCompleta, "'help' lista los comandos principales");
}

void probarComandos(Cli& cli) {
    const fs::path png = cli.tmp / "circulo.png";
    const nlohmann::json crear = {
        {"command", "image.create"},
        {"args", {{"output", png.string()}, {"width", 16}, {"shape", "circle"}, {"color", "rojo"}}}};
    auto r = cli.solicitud(crear);
    check(esOk(r) && r.json["result"].value("created", false) && fs::exists(png),
          "image.create genera el PNG en disco");

    r = cli.solicitud(crear);
    check(r.codigo == 2 && esError(r, "already_exists") && fs::exists(png),
          "image.create no pisa un archivo existente sin overwrite");

    auto conOverwrite = crear;
    conOverwrite["args"]["overwrite"] = true;
    conOverwrite["args"]["color"] = "azul";
    r = cli.solicitud(conOverwrite);
    check(esOk(r), "image.create con overwrite=true reemplaza el archivo");

    r = cli.solicitud({{"command", "image.info"}, {"args", {{"path", png.string()}}}});
    check(esOk(r) && r.json["result"]["image"].value("width", 0) == 16 &&
              r.json["result"]["image"].value("height", 0) == 16 &&
              r.json["result"]["image"]["averageColor"].value("name", "") == "azul",
          "image.info lee medidas y color del PNG reemplazado");

    r = cli.solicitud({{"command", "image.info"}, {"args", {{"path", (cli.tmp / "no_existe.png").string()}}}});
    check(r.codigo == 1 && esError(r, "read_failed"), "image.info de un archivo inexistente devuelve read_failed y 1");

    r = cli.solicitud({{"command", "image.create"},
                       {"args", {{"output", (cli.tmp / "x.png").string()}, {"shape", "estrella"}}}});
    check(r.codigo != 0 && r.json.is_object() && r.json.value("ok", true) == false,
          "image.create rechaza una forma desconocida");

    const fs::path wav = cli.tmp / "moneda.wav";
    r = cli.solicitud({{"command", "sound.create"},
                       {"args", {{"output", wav.string()}, {"wave", "square"}, {"duration", 0.1}}}});
    check(esOk(r) && fs::exists(wav), "sound.create genera el WAV en disco");

    r = cli.solicitud({{"command", "sound.info"}, {"args", {{"path", wav.string()}}}});
    check(esOk(r) && r.json["result"]["audio"].value("format", "") == "wav" &&
              r.json["result"]["audio"].value("silent", true) == false,
          "sound.info lee el WAV generado");

    r = cli.solicitud({{"command", "pixel.palette"}, {"args", {{"listPresets", true}}}});
    check(esOk(r) && r.json["result"]["presets"].is_array() && !r.json["result"]["presets"].empty(),
          "pixel.palette con listPresets devuelve los presets");

    r = cli.solicitud({{"command", "pixel.palette"}, {"args", {{"preset", "no-existe"}}}});
    check(r.codigo == 2 && esError(r, "invalid_request"), "pixel.palette con preset desconocido devuelve invalid_request");
}

void probarServeJsonl(Cli& cli) {
    pr::fijarEntorno("FUNSHI_ASSETS_NO_REGISTER", "1");
    const fs::path home = cli.tmp / "home_sin_registro";
    pr::fijarEntorno("FUNSHI_HOME", home.string());

    const std::string entrada = std::string(R"({"id":1,"command":"version"})") + "\n" +
                                "\n" +
                                "   \n" +
                                "{json roto\n" +
                                R"({"id":"b","command":"no.existe","args":{"output":"x"}})" + "\r\n" +
                                R"({"command":"help"})" + "\n";
    const auto r = cli.correr("--serve-jsonl", &entrada);
    check(r.codigo == 0, "--serve-jsonl termina con 0 al cerrarse stdin");
    // JSONL: cada respuesta termina en \n, tambien en Windows, donde stdout en
    // modo texto la convertia en \r\n.
    check(r.salida.find('\r') == std::string::npos && !r.salida.empty() && r.salida.back() == '\n',
          "--serve-jsonl termina cada linea con \\n y sin \\r");

    std::vector<nlohmann::json> respuestas;
    bool todasJson = true;
    for (const auto& l : lineas(r.salida)) {
        const auto j = nlohmann::json::parse(l, nullptr, false);
        if (j.is_discarded() || !j.is_object()) {
            todasJson = false;
        } else {
            respuestas.push_back(j);
        }
    }
    check(todasJson, "--serve-jsonl solo escribe JSON en stdout, una respuesta por linea");
    check(respuestas.size() == 4, "--serve-jsonl responde una vez por solicitud e ignora las lineas vacias");
    if (respuestas.size() == 4) {
        check(respuestas[0].value("id", 0) == 1 && respuestas[0].value("ok", false),
              "--serve-jsonl devuelve el id numerico de la solicitud");
        check(!respuestas[1].contains("id") && respuestas[1]["error"].value("code", "") == "invalid_json",
              "--serve-jsonl reporta la linea rota y sigue atendiendo");
        check(respuestas[2].value("id", "") == "b" && respuestas[2]["error"].value("code", "") == "unknown_command",
              "--serve-jsonl devuelve el id de texto y acepta lineas con \\r\\n");
        check(!respuestas[3].contains("id") && respuestas[3].value("ok", false),
              "--serve-jsonl responde sin id cuando la solicitud no lo trae");
    }
    check(!fs::exists(home / "registry" / "assets.json"),
          "--serve-jsonl no se registra con FUNSHI_ASSETS_NO_REGISTER=1");
}

void probarRegistro(Cli& cli, const std::string& version) {
    pr::borrarEntorno("FUNSHI_ASSETS_NO_REGISTER");

    const fs::path home = cli.tmp / "home_register";
    pr::fijarEntorno("FUNSHI_HOME", home.string());
    auto r = cli.correr("--register");
    const fs::path reg = home / "registry" / "assets.json";
    check(esOk(r) && r.json["result"].value("registered", false), "--register responde registered=true");
    check(fs::exists(reg), "--register escribe registry/assets.json en FUNSHI_HOME");
    if (fs::exists(reg)) {
        const auto j = nlohmann::json::parse(pr::leerArchivo(reg), nullptr, false);
        check(!j.is_discarded() && j.value("tool", "") == "assets" && j.value("version", "") == version &&
                  j.value("transport", "") == "jsonl-stdio" && j["args"] == nlohmann::json::array({"--serve-jsonl"}),
              "registry/assets.json anuncia la herramienta, la version y --serve-jsonl");
        check(!j.is_discarded() && fs::exists(fs::path(j.value("executable", ""))),
              "registry/assets.json apunta al ejecutable real");
    }

    const fs::path homeServe = cli.tmp / "home_serve";
    pr::fijarEntorno("FUNSHI_HOME", homeServe.string());
    const std::string vacio;
    r = cli.correr("--serve-jsonl", &vacio);
    check(r.codigo == 0 && fs::exists(homeServe / "registry" / "assets.json"),
          "--serve-jsonl se registra en FUNSHI_HOME al arrancar");

    pr::borrarEntorno("FUNSHI_HOME");
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "Uso: funshi-assets-cli-tests <ruta a FunshiAssets> <version esperada>\n";
        return 2;
    }
    pr::CarpetaTemporal tmp("funshi_assets_cli");
    Cli cli;
    cli.binario = fs::absolute(argv[1]);
    cli.tmp = tmp.ruta;
    const std::string version = argv[2];
    if (!fs::is_regular_file(cli.binario)) {
        std::cerr << "No existe el binario: " << cli.binario.string() << "\n";
        return 2;
    }

    probarArgumentos(cli, version);
    probarContrato(cli, version);
    probarComandos(cli);
    probarServeJsonl(cli);
    probarRegistro(cli, version);
    return pr::terminar("CLI");
}
