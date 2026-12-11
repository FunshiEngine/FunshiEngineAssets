# Estructura y relaciones del proyecto — FunshiEngineAssets

## 1. Descripción general

`FunshiEngineAssets` es una biblioteca C++17 y herramienta CLI independiente dedicada a la generación e inspección de assets del ecosistema `FunshiEngine`.

Se construye exclusivamente mediante [CMakeLists.txt](../CMakeLists.txt) y produce hasta tres artefactos:

- **`funshi_assets`** (alias `FunshiEngine::Assets`): biblioteca estática reutilizable por `FunshiEngineCLI`, `FunshiEngineOpenGL`, `FunshiEngineVulkan` u otras herramientas.
- **`FunshiAssets`**: ejecutable CLI standalone basado en solicitudes JSON (`--request`, `--request-file`).
- **`funshi-assets-tests`**: ejecutable de pruebas unitarias registrado en `CTest`.

---

## 2. Árbol de archivos

```text
FunshiEngineAssets/
├── .github/
│   ├── COMMIT_TEMPLATE.md            # Convención de mensajes de commit
│   ├── PULL_REQUEST_TEMPLATE.md      # Plantilla de pull requests
│   └── workflows/
│       ├── ci.yml                    # Linux/Windows, IA on/off y compilación del MCP
│       └── release.yml               # Binarios de FunshiAssets al crear un tag v*
├── doc/
│   ├── README.md                     # Índice de la documentación
│   ├── ARQUITECTURA.md               # Capas, diseño interno y puntos de extensión
│   ├── MANUAL_DE_USO.md              # Guía C++ y referencia completa de la CLI JSON
│   ├── PROJECT_STRUCTURE.md          # Este documento
│   ├── FLUJO_DE_RAMAS.md             # Convención de ramas y PRs
│   ├── DocuTecnicoBugs.md            # Registro técnico de bugs
│   └── uml/
│       ├── ArquitecturaUML.md        # Diagramas UML de capas, componentes y secuencias
│       └── DiagramaClases.md         # Diagramas de tipos, estructuras y API pública
├── extern/
│   ├── miniz/                        # Compresión DEFLATE/zlib para escritura PNG
│   ├── nlohmann/
│   │   └── json.hpp                  # Parser/serializador JSON header-only
│   └── stb_image/                    # Decodificación de imágenes para describirImagen
├── include/
│   └── funshi_assets/
│       ├── FunshiAssets.h            # Cabecera umbrella con todos los módulos
│       ├── ImagenesAsset.h           # Formas PNG, colores, guardarPngRgba y describirImagen
│       ├── TexturasProcedurales.h    # Texturas difusas, paquetes PBR y skybox cubemap
│       ├── GeneradorMallas.h         # Mallas 3D paramétricas (.obj)
│       ├── SonidosAsset.h            # Síntesis WAV de efectos y describirSonido
│       ├── MusicaAsset.h             # Secuenciador musical multi-instrumento a WAV
│       └── TerrenoAsset.h            # Terrenos procedurales, erosión y formato .ftern
├── src/
│   ├── imagenes/
│   │   └── ImagenesAsset.cpp
│   ├── texturas/
│   │   └── TexturasProcedurales.cpp
│   ├── mallas/
│   │   └── GeneradorMallas.cpp
│   ├── audio/
│   │   ├── SonidosAsset.cpp
│   │   └── MusicaAsset.cpp
│   ├── terreno/
│   │   ├── RuidoTerreno.h/.cpp       # fBm, Ridged Multifractal, Domain Warping y presets
│   │   ├── ErosionTerreno.h/.cpp     # Erosión térmica (Musgrave) e hidráulica (Beyer)
│   │   └── TerrenoAsset.cpp          # Auto-splatmap, redimensionamiento, .ftern y PNG/RAW16
│   ├── ia/                           # Espacio reservado para pipelines pesados / IA
│   └── cli/
│       └── main.cpp                  # Punto de entrada del binario FunshiAssets
├── tests/
│   ├── AssetsTests.cpp               # Pruebas unitarias standalone de todos los módulos
│   ├── PruebasCli.cpp                # Pruebas de punta a punta del binario FunshiAssets
│   ├── PruebasIa.cpp                 # Pruebas del puente hacia FunshiEngineAI
│   ├── WorkerIaFalso.cpp             # Worker falso de FunshiEngineAI para PruebasIa
│   └── Comun.h                       # Utilidades compartidas de las pruebas
├── CHANGELOG.md                      # Cambios de cada versión (tags vX.Y.Z)
├── CMakeLists.txt                    # Configuración única de build (y versión del proyecto)
├── LICENSE                           # Apache License 2.0
├── NOTICE                            # Aviso legal y resumen de terceros
├── THIRD_PARTY_NOTICES.md            # Detalle de licencias de miniz, nlohmann/json y stb_image
├── README.md                         # Presentación, build rápido e índice
└── .gitignore                        # Ignora build/, .local/, .venv/, modelos y pesos
```

---

## 3. Responsabilidades por módulo

| Carpeta / Archivo | Responsabilidad | Dependencias internas | Dependencias externas |
|---|---|---|---|
| `src/imagenes/` | Generación de sprites geométricos, codificación PNG RGBA8 y descripción textual de imágenes | — | `miniz`, `stb_image`, `nlohmann/json` |
| `src/texturas/` | Patrones procedurales, mapas normales/especulares PBR y cubemaps Skybox | `imagenes` (`ColorRgba`, `guardarPngRgba`) | STL |
| `src/mallas/` | Generación de primitivas 3D, `loft`, `limb`, composición multi-parte y escritura `.obj` | — | `nlohmann/json` |
| `src/audio/SonidosAsset.cpp` | Síntesis de ondas/barridos/ruido a WAV 16-bit y análisis de envolvente | — | `nlohmann/json` |
| `src/audio/MusicaAsset.cpp` | Secuenciador por pasos multi-instrumento a WAV 16-bit | — | `nlohmann/json` |
| `src/terreno/` | Generación procedural de terrenos, erosión térmica/hidráulica, auto-splatmap, redimensionamiento y codec `.ftern`/RAW16 | `imagenes` (`guardarPngRgba`) | `miniz`, `nlohmann/json` |
| `src/ia/` | Futuro alojamiento de generadores asistidos por IA o herramientas pesadas (opcional vía `FUNSHI_ASSETS_ENABLE_AI`) | Por definir | Opcionales |
| `src/cli/main.cpp` | Interfaz JSON standalone (`FunshiAssets`), validación de argumentos y códigos de salida | Todos los módulos públicos | `nlohmann/json` |
| `tests/AssetsTests.cpp` | Verificación determinista en carpetas temporales de todos los generadores y del alias `funshi::recursos` | Todos los módulos públicos | `nlohmann/json` |
| `tests/PruebasCli.cpp` | Lanza `FunshiAssets` como proceso y revisa contrato JSON, códigos de salida, `--serve-jsonl` y `--register` | Binario `FunshiAssets` | `nlohmann/json` |
| `tests/PruebasIa.cpp` | Descubrimiento de `registry/ai.json` e invocación JSONL contra `WorkerIaFalso` | `ia`, `ecosistema` | `nlohmann/json` |

---

## 4. Relación con otros repositorios del ecosistema

### 4.1 Modo standalone vs. modo embebido

`CMakeLists.txt` detecta automáticamente si `FunshiEngineAssets` es el proyecto raíz (`CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR`):

- **Standalone**: compila `funshi_assets`, `FunshiAssets` (CLI) y `funshi-assets-tests`.
- **Embebido** (`add_subdirectory` o `FetchContent` desde `FunshiEngineCLI`, `FunshiEngineOpenGL`, etc.): por defecto compila solo `funshi_assets` (a menos que el proyecto padre active `FUNSHI_ASSETS_BUILD_CLI` o `FUNSHI_ASSETS_BUILD_TESTS`).

### 4.2 Prevención de símbolos duplicados

Al enlazarse junto a `FunshiEngineOpenGL` o `FunshiEngineCLI`:
- Si el target `funshi_miniz` ya existe, `funshi_assets` se enlaza contra él en lugar de compilar `funshi_assets_miniz`.
- Si el target `funshi_engine` ya existe, `FUNSHI_ASSETS_BUNDLE_STB_IMPL` toma valor `OFF` por defecto porque `funshi_engine` ya compila `stb_image_impl.cpp`.

### 4.3 Convención de artefactos locales

Los builds locales de desarrollo (como `.local/build`), notas temporales y modelos/pesos descargados (`models/`, `weights/`, `*.gguf`, `*.safetensors`, `*.onnx`) están ignorados en `.gitignore` y nunca deben versionarse.
