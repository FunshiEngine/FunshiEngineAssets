# Arquitectura — FunshiEngineAssets

Documento de diseño de `FunshiEngineAssets`: propósito, capas, regla de dependencias, funcionamiento interno de cada generador, contrato JSON de la CLI y puntos de extensión.

- Árbol de archivos y módulos: [PROJECT_STRUCTURE.md](PROJECT_STRUCTURE.md)
- Diagramas UML de arquitectura y secuencias: [uml/ArquitecturaUML.md](uml/ArquitecturaUML.md)
- Diagramas de tipos y API: [uml/DiagramaClases.md](uml/DiagramaClases.md)
- Referencia de uso: [MANUAL_DE_USO.md](MANUAL_DE_USO.md)

---

## 1. Propósito y contexto

`FunshiEngineAssets` existe para desacoplar la **generación e inspección de assets** del núcleo gráfico (`FunshiEngineOpenGL`), de otros backends (`FunshiEngineVulkan`) y de la automatización del motor (`FunshiEngineCLI`).

Esta separación resuelve dos objetivos simultáneos:
1. **Reutilización limpia**: tanto una CLI/agente como un editor gráfico pueden enlazar `FunshiEngine::Assets` o invocar `FunshiAssets` sin duplicar código ni arrastrar OpenGL, GLFW, ImGui, Assimp o Bullet.
2. **Aislamiento de futuras cargas pesadas**: permite incorporar pipelines pesados o generación asistida por IA en `src/ia/` (controlados por `FUNSHI_ASSETS_ENABLE_AI`) sin incrementar el peso ni los tiempos de compilación del motor principal.

---

## 2. Capas y regla de dependencias

```text
  Consumidores     FunshiAssets (src/cli/)     FunshiEngineCLI     FunshiEngineOpenGL
                              │                       │                    │
                              └───────────────────────┴────────────────────┘
                                                      ▼
  API Pública      include/funshi_assets/ (FunshiAssets.h + 5 cabeceras de dominio)
                                                      │
  Generadores      src/texturas/ ──► src/imagenes/    │    src/mallas/    src/audio/    src/ia/
                                          │           │         │             │
  Base mínima      extern/ (miniz · stb_image · nlohmann/json)  +  C++17 STL
```

Reglas arquitectónicas:

1. **Dependencias estrictamente descendentes**: ningún módulo en `src/` conoce `src/cli/`, ni ningún motor del ecosistema.
2. **Cero dependencias gráficas ni de sistema**: todos los generadores operan puramente en memoria (CPU) y escriben archivos estándar (`.png`, `.obj`, `.wav`).
3. **E/S y transporte aislados en el borde**: los módulos de librería reciben rutas (`std::filesystem::path`) y devuelven `bool` + `std::string& error` (o `nlohmann::json`). Nunca leen `stdin` ni imprimen en `stdout`/`stderr`; eso pertenece exclusivamente a `src/cli/main.cpp`.
4. **Compatibilidad al embeberse**: `CMakeLists.txt` detecta si el árbol padre ya provee `funshi_miniz` o `funshi_engine` (que compila `stb_image_impl.cpp`) para evitar colisiones de símbolos al enlazar estáticamente en otros repositorios.

---

## 3. Diseño interno por módulo

### 3.1 `imagenes` (`ImagenesAsset`)

- **Codificación PNG sin `libpng`**: implementa la escritura directa de chunks PNG (`IHDR`, `IDAT`, `IEND`) con CRC32 propio y compresión DEFLATE mediante `miniz` (`mz_compress`), produciendo archivos RGBA8 válidos desde buffers en memoria (`guardarPngRgba`).
- **Rasterizado 2D**: `crearImagen` evalúa funciones implícitas de distancia / pertenencia por píxel para `Rectangulo`, `Circulo`, `Triangulo`, `Marco`, `Pacman` y `Anillo`, mezclando forma y fondo.
- **Inspección descriptiva**: `describirImagen` decodifica con `stb_image`, cuantiza colores dominantes, asigna nombres legibles en español (`nombreColor`), calcula la caja opaca (`opaqueBounds`) y construye una cuadrícula ASCII compacta (`preview`) útil para agentes y herramientas sin interfaz gráfica.

### 3.2 `texturas` (`TexturasProcedurales`)

- **Campos de altura y ruido determinista**: utiliza hashing determinista por semilla (`seed`) y ruido fraccional (value noise / fBm tileable) para garantizar que la misma semilla reproduzca exactamente el mismo asset y que los bordes encajen sin costuras.
- **Generación PBR (`crearPaqueteMaterialPbr`)**: construye un mapa de altura + rugosidad según el `PatronTextura`, deriva el `diffuse`, calcula gradientes finitos (Sobel / diferencias centrales escaladas por `fuerzaNormal`) para sintetizar el mapa `normal` en espacio tangente y produce el mapa `specular`.
- **Cubemaps Skybox (`crearSkyboxCubemap`)**: proyecta cada píxel de las 6 caras (`+X`, `-X`, `+Y`, `-Y`, `+Z`, `-Z`) a su vector unitario 3D en la esfera celeste y evalúa el gradiente de cielo, disco solar/lunar, neblina de horizonte y nubes según el `preset` (`desert`, `dusk`, `day`, `night`), garantizando continuidad exacta en las aristas del cubo.

### 3.3 `mallas` (`GeneradorMallas`)

- **Builder geométrico interno (`MallaBuilder`)**: acumula vértices (`pos`, `uv`, `normal`) y triángulos indexados con soporte para etiquetas de material (`usemtl`).
- **Primitivas + composición**: cada entrada de `parts` (o la especificación raíz) se genera en espacio local, opcionalmente proyecta UVs a escala mundial (`uvWorldScale`), aplica escala, rotación Euler y traslación en `transformarYAnexar`, y se fusiona en la malla global.
- **Modelado orgánico paramétrico**: además de sólidos arquitectónicos (`box`, `tapered_box`, `ramp`, `arch`, `cylinder`, `frustum`, `cone`, `dome`, `sphere`, `capsule`), provee `loft` (extrusión entre anillos elípticos/asimétricos `frontZ`/`backZ`) y `limb` (segmentos tubulares orientados de `from` a `to` con radios `startRadius`/`midRadius`/`endRadius`).
- **Exportación `.obj`**: escribe un archivo Wavefront `.obj` limpio con normales normalizadas y retorna `ResumenMallaGenerada` (`vertices`, `triangulos`, `partes`).

### 3.4 `audio` (`SonidosAsset` y `MusicaAsset`)

- **Efectos SFX (`SonidosAsset`)**: sintetiza formas de onda (`Seno`, `Cuadrada`, `Triangular`, `Sierra`, `Ruido`) con barrido lineal opcional (`frecuencia` → `frecuenciaFinal`) y envolvente de ataque/caída suave para evitar clics. Escribe cabecera RIFF/WAVE PCM 16-bit mono y ofrece `describirSonido` para leer métricas (`peak`, `rms`, `silent`, `envelope`).
- **Secuenciador musical (`MusicaAsset`)**: divide la pieza en pasos de semicorchea (16 por compás) según `bpm` y `bars`, mezcla múltiples pistas con envolventes ADSR e instrumentos sintetizados (percusión `kick`/`snare`/`hihat` y melódicos `bass`, `guitar`, `synth_lead`, `pad`, `brass`, `piano`, `bell`), aplica limitación suave (`tanh`) para evitar clipping y exporta a WAV PCM 16-bit mono.

### 3.5 `terreno` (`RuidoTerreno`, `ErosionTerreno`, `TerrenoAsset`)

- **Generación fractal (`RuidoTerreno`)**: combina ruido gradiente 2D con interpolación quíntica, `fBm`, `Ridged Multifractal` (Musgrave 1989), `Domain Warping` (Quilez), terrazas, máscara radial de isla y perfiles de dunas/volcán para resoluciones configurables $2^n + 1$ (`33..4097`).
- **Erosión física (`ErosionTerreno`)**: ejecuta erosión térmica por ángulo de talud (doble búfer simétrico en vecindad de 8 celdas) seguida de erosión hidráulica basada en partículas/gotas (Beyer 2015) con pincel circular ponderado, inercia, capacidad de sedimento y acumulación de caudal en `mapaFlujo`.
- **Auto-splatmap y formato `.ftern` (`TerrenoAsset`)**: clasifica cada texel en 4 canales RGBA8 normalizados (`R + G + B + A == 255`: pasto, roca, arena/cauce, nieve), genera la máscara de vegetación, inicializa el `holemap` y serializa todos los mapas junto a `tamanoChunk` y `tamanoMundo` en un archivo binario `FTRN` comprimido con `miniz` (v1 con 4 canales de splatmap; v2, que agrega `canalesSplat` a la cabecera, cuando un editor sumó capas de a grupos de 4, hasta 1024), además de soportar `redimensionarTerreno`, RAW 16-bit y vistas topográficas PNG con hillshading.

### 3.6 `cli` (`FunshiAssets`)

- **Protocolo JSON uniforme**: procesa `--request` (stdin) o `--request-file <archivo>`, valida parámetros y sobreescritura (`overwrite`), delega en `funshi::assets::*` y serializa siempre `{"ok": true, "result": ...}` o `{"ok": false, "error": {"code", "message"}}`.

---

## 4. Manejo de errores y garantías

- Todos los generadores crean automáticamente los directorios padre (`std::filesystem::create_directories`) cuando es necesario y validan dimensiones/parámetros antes de escribir.
- Ante fallo de E/S o parámetro inválido, devuelven `false` (o `nlohmann::json(nullptr)` en funciones de lectura) y rellenan el parámetro `std::string& error` con un mensaje descriptivo.
- Ninguna función pública lanza excepciones hacia el consumidor salvo agotamiento de memoria del sistema.

---

## 5. Puntos de extensión

- **Nuevo generador procedural**: añadir cabecera pública en `include/funshi_assets/`, implementación en el subdirectorio temático de `src/`, registrarlo en `CMakeLists.txt`, exponer su comando en `src/cli/main.cpp` y sumar casos en `tests/AssetsTests.cpp`.
- **Backends pesados / IA (`src/ia/`)**: encapsular detrás de `FUNSHI_ASSETS_ENABLE_AI` para mantener liviana la compilación base C++17 cuando no se requiera inferencia ni dependencias pesadas.
- **Compatibilidad de namespace**: `funshi::assets` es el namespace canónico; `funshi::recursos` se mantiene como alias (`using namespace funshi::assets;`) para permitir migraciones graduales sin romper código existente.
