# FunshiEngineAssets

<div align="center">
  <strong>Librería y herramienta de generación de assets del ecosistema FunshiEngine</strong>
  <br/>
  Escrito en C++17 · Sin dependencias gráficas ni del motor · Librería estática + CLI JSON
  <br/><br/>
  <a href="https://github.com/FunshiEngine/FunshiEngineAssets/actions/workflows/ci.yml"><img src="https://github.com/FunshiEngine/FunshiEngineAssets/actions/workflows/ci.yml/badge.svg" alt="CI"/></a>
</div>

---

`FunshiEngineAssets` centraliza la generación e inspección de recursos del ecosistema [FunshiEngine](https://github.com/FunshiEngine): imágenes 2D en PNG, motor determinista de pixel art (lienzo indexado por paleta, primitivas, cuantización 8×/`cell_mode`, extracción Median-Cut y 16 variantes autotile con JSON Tiled), texturas procedurales y paquetes PBR, cubemaps de Skybox, mallas 3D paramétricas en `.obj`, terrenos procedurales con erosión física (`.ftern`), efectos de sonido WAV y síntesis musical multi-pista.

Al vivir en un repositorio independiente, permite aislar tanto los generadores procedurales actuales como futuros pipelines pesados o asistidos por IA (`src/ia/`) sin acoplar dependencias al núcleo de `FunshiEngineOpenGL` ni a `FunshiEngineCLI`.

---

## Requisitos

### Sistema operativo
- **Linux** (GCC / Clang con soporte C++17)
- **Windows** (MSVC o MinGW-w64 / MSYS2 con C++17)
- **macOS** (Apple Clang con C++17)

### Herramientas de compilación
- **CMake 3.15+**
- Compilador C/C++ con estándar **C++17**
- No requiere OpenGL, GLFW, ImGui, Assimp, Bullet ni bibliotecas externas instaladas en el sistema: sus dependencias mínimas (`miniz`, `stb_image`, `nlohmann/json`) están incluidas en `extern/`.

---

## Instalación y compilación

```bash
# 1. Clonar el repositorio
git clone https://github.com/FunshiEngine/FunshiEngineAssets.git
cd FunshiEngineAssets

# 2. Configurar
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release

# 3. Compilar
cmake --build build -j$(nproc)
```

### Opciones CMake principales

| Opción | Default | Descripción |
|---|---|---|
| `FUNSHI_ASSETS_BUILD_CLI` | `ON` (standalone) / `OFF` (embebido) | Compilar el ejecutable standalone `FunshiAssets` |
| `FUNSHI_ASSETS_BUILD_TESTS` | `ON` (standalone) / `OFF` (embebido) | Compilar la suite de pruebas unitarias con CTest |
| `FUNSHI_ASSETS_ENABLE_AI` | `OFF` | Habilitar puente JSONL hacia el worker headless `FunshiEngineAI --asset-worker` (`registry/ai.json`) |
| `FUNSHI_ASSETS_BUNDLE_MINIZ` | `ON` | Compilar `miniz` si el proyecto padre no define `funshi_miniz` |
| `FUNSHI_ASSETS_BUNDLE_STB_IMPL` | `ON` (`OFF` si existe `funshi_engine`) | Compilar `stb_image_impl.cpp` dentro de `funshi_assets` |

---

## Ejecución rápida (CLI standalone)

```bash
./build/FunshiAssets help
./build/FunshiAssets version

# Generar una malla 3D .obj
echo '{"command":"mesh.create","args":{"output":"/tmp/caja.obj","primitive":"box","size":[2,1,2],"overwrite":true}}' \
  | ./build/FunshiAssets --request

# Registrar el binario en <FUNSHI_HOME>/registry/assets.json y abrir sesion JSONL persistente
./build/FunshiAssets --register
./build/FunshiAssets --serve-jsonl

# Generar un sprite de pixel art con paleta exacta y grilla ASCII
echo '{"command":"pixel.render","args":{"output":"/tmp/espada.png","width":16,"height":16,"palettePreset":"endesga16","ops":[{"op":"line","x1":3,"y1":12,"x2":12,"y2":3,"color":4},{"op":"outline","color":0}],"overwrite":true}}' \
  | ./build/FunshiAssets --request
```

---

## Pruebas

```bash
ctest --test-dir build --output-on-failure
```

Ejecuta tres suites:

| Prueba | Qué valida |
|---|---|
| `funshi-assets-tests` | Generación e inspección de imágenes PNG, compatibilidad de namespace, texturas procedurales, paquetes PBR, skybox de 6 caras, mallas, audio, terrenos, pixel art y el registro `assets.json`. |
| `funshi-assets-cli-tests` | El binario `FunshiAssets` de punta a punta: argumentos, contrato JSON y códigos de salida, `--serve-jsonl`, `overwrite` y `--register`. |
| `funshi-assets-ia-tests` | El puente hacia FunshiEngineAI con un worker falso (`funshi-assets-fake-ai-worker`): descubrimiento de `registry/ai.json` y, con `-DFUNSHI_ASSETS_ENABLE_AI=ON`, la ida y vuelta JSONL con un proceso real. |

El CI (`.github/workflows/ci.yml`) corre las tres en Linux (GCC) y Windows (MSVC), con el puente IA apagado y encendido, y compila `FunshiEngineMCP` contra el checkout para detectar cambios que rompan a un consumidor.

---

## Integración en otros repositorios (CMake)

```cmake
add_subdirectory(extern/FunshiEngineAssets EXCLUDE_FROM_ALL)
target_link_libraries(mi_target PRIVATE FunshiEngine::Assets)
```

Si el repositorio padre ya define `funshi_miniz` o `funshi_engine` (como `FunshiEngineCLI` o `FunshiEngineOpenGL`), `CMakeLists.txt` detecta esos targets automáticamente para evitar símbolos duplicados de `miniz` y `stb_image`.

---

## Versiones

La versión sale de `project(... VERSION)` en `CMakeLists.txt` (el CLI la toma de ahí). Los cambios de cada versión están en [CHANGELOG.md](CHANGELOG.md). Al crear un tag `vX.Y.Z` sobre `main`, `.github/workflows/release.yml` comprueba que coincida con esa versión y publica `FunshiAssets` para Linux y Windows en la GitHub Release.

---

## Documentación

- [doc/README.md](doc/README.md) – Índice general de la documentación
- [doc/MANUAL_DE_USO.md](doc/MANUAL_DE_USO.md) – Guía de uso de la librería C++ y referencia completa de comandos JSON
- [doc/ARQUITECTURA.md](doc/ARQUITECTURA.md) – Diseño por capas, algoritmos internos y puntos de extensión
- [doc/PROJECT_STRUCTURE.md](doc/PROJECT_STRUCTURE.md) – Estructura de carpetas, responsabilidades y relación con el ecosistema
- [doc/uml/ArquitecturaUML.md](doc/uml/ArquitecturaUML.md) – Diagramas UML de capas, componentes, secuencias y despliegue (Mermaid)
- [doc/uml/DiagramaClases.md](doc/uml/DiagramaClases.md) – Diagramas de tipos, estructuras y API por módulo (Mermaid)
- [doc/FLUJO_DE_RAMAS.md](doc/FLUJO_DE_RAMAS.md) – Convención de ramas y pull requests
- [doc/DocuTecnicoBugs.md](doc/DocuTecnicoBugs.md) – Registro técnico de incidencias y soluciones

---

## Licencia

**Copyright 2026 Gianfranco Ivan Enrique**

El código propio del repositorio se distribuye bajo la **Apache License 2.0** (ver [LICENSE](LICENSE) y [NOTICE](NOTICE)).

Las bibliotecas de terceros integradas (`miniz`, `nlohmann/json`, `stb_image`) conservan sus licencias originales y **no están cubiertas por la Apache License 2.0**. Consulta [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) para el detalle completo de licencias, titulares y ubicaciones.
