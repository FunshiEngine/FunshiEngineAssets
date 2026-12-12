/*
    FunshiEngineAssets - Generacion de assets para el ecosistema FunshiEngine
    Copyright 2026 Gianfranco Ivan Enrique
    SPDX-License-Identifier: Apache-2.0
*/
// Worker falso de FunshiEngineAI (`--asset-worker`) para las pruebas del puente IA.
// Lee una solicitud JSONL por stdin y responde segun el comando:
//   fail    -> {"ok":false,"error":{...}}
//   garbage -> una linea que no es JSON
//   silent  -> no responde nada
//   otro    -> eco: {"ok":true,"result":{"command","args","argv"}}
// Con el argumento --cerrar-sin-leer termina enseguida sin leer stdin, como un
// worker que se cae al arrancar.
// Es un ejecutable C++ (no un script) para que corra igual en Linux y Windows.
#include <nlohmann/json.hpp>

#include <iostream>
#include <string>

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--cerrar-sin-leer") return 0;
    }

    std::string linea;
    std::getline(std::cin, linea);
    if (!linea.empty() && linea.back() == '\r') linea.pop_back();

    const auto pedido = nlohmann::json::parse(linea, nullptr, false);
    if (pedido.is_discarded() || !pedido.is_object()) {
        std::cout << nlohmann::json{{"ok", false},
                                    {"error", {{"code", "invalid_json"}, {"message", "pedido no es JSON"}}}}
                         .dump()
                  << "\n";
        return 0;
    }

    const std::string comando = pedido.value("command", std::string());
    const nlohmann::json id = pedido.contains("id") ? pedido["id"] : nlohmann::json();

    if (comando == "silent") return 0;
    if (comando == "garbage") {
        std::cout << "esto no es json\n";
        return 0;
    }
    if (comando == "fail") {
        std::cout << nlohmann::json{{"id", id},
                                    {"ok", false},
                                    {"error", {{"code", "boom"}, {"message", "fallo simulado"}}}}
                         .dump()
                  << "\n";
        return 0;
    }

    nlohmann::json args = nlohmann::json::array();
    for (int i = 1; i < argc; ++i) args.push_back(argv[i]);
    std::cout << nlohmann::json{{"id", id},
                                {"ok", true},
                                {"result",
                                 {{"command", comando},
                                  {"args", pedido.contains("args") ? pedido["args"] : nlohmann::json()},
                                  {"requestId", id},
                                  {"argv", args}}}}
                     .dump()
              << "\n";
    return 0;
}
