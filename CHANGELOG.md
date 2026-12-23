# Changelog

Todos los cambios relevantes de `FunshiEngineAssets` se registran en este archivo.
El formato sigue [Keep a Changelog](https://keepachangelog.com/es-ES/1.1.0/) y las versiones siguen [SemVer](https://semver.org/lang/es/).
La versión sale de `project(... VERSION)` en `CMakeLists.txt`, y el tag `vX.Y.Z` tiene que coincidir con ella.

## [Sin publicar]

## [0.2.1] - 2026-12-23

### Corregido

- Puente IA en Linux: si el worker de FunshiEngineAI se cerraba antes de leer la solicitud, la escritura en el pipe mandaba SIGPIPE y mataba al proceso que llama (FunshiAssets, la CLI o el motor). Ahora `invocarWorkerAiJsonl` devuelve un error que lo explica.
- `--serve-jsonl` en Windows terminaba cada línea con `\r\n` porque stdout estaba en modo texto. Ahora escribe `\n`, igual que en Linux.

## [0.2.0] - 2026-12-12

Primera versión con tag. Reúne todo lo integrado en `main` hasta ahora.

### Agregado

- Biblioteca estática `funshi_assets` (alias `FunshiEngine::Assets`) para embeber en la CLI, el motor y el MCP, con detección de `funshi_miniz` y `stb_image` del proyecto padre.
- Generadores de imágenes PNG con formas, texturas procedurales, paquetes PBR, skybox de 6 caras, mallas `.obj` paramétricas y multi-parte, efectos de sonido WAV y música multi-pista.
- Terrenos procedurales con erosión física, auto-splatmap y formato `.ftern` (v2 con cantidad de canales variable), más `terrain.generate`, `terrain.info` y `terrain.resize`.
- Corte de spritesheets y validación de tilesets JSON.
- Motor determinista de pixel art: lienzo indexado por paleta, cuantización, extracción de paletas y 16 variantes autotile con JSON Tiled.
- CLI standalone `FunshiAssets` con `--request`, `--request-file`, `--serve-jsonl` y `--register` (`registry/assets.json` en `FUNSHI_HOME`).
- Puente opcional hacia FunshiEngineAI (`FUNSHI_ASSETS_ENABLE_AI`).
- CI en Linux (GCC) y Windows (MSVC), con el puente IA apagado y encendido, más una compilación de FunshiEngineMCP contra el checkout.
- Pruebas de punta a punta del CLI y pruebas del puente IA con un worker falso.
- Workflow de release que publica `FunshiAssets` para Linux y Windows al crear un tag `v*`.
