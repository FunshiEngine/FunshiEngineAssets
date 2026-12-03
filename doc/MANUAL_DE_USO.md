# Manual de uso — FunshiEngineAssets

Guía completa para usar `FunshiEngineAssets` de dos maneras:

1. **Como librería C++17** (`FunshiEngine::Assets`), enlazada desde `FunshiEngineCLI`, `FunshiEngineOpenGL` u otra aplicación.
2. **Como herramienta CLI standalone** (`FunshiAssets`), mediante peticiones JSON por entrada estándar o archivo.

---

## 1. Compilación e instalación rápida

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
ctest --test-dir build --output-on-failure
```

Artefactos generados en `build/`:
- `libfunshi_assets.a` (Linux/macOS) o `funshi_assets.lib` (Windows): librería estática.
- `FunshiAssets` / `FunshiAssets.exe`: binario CLI standalone.
- `funshi-assets-tests`: ejecutable de pruebas unitarias.

---

## 2. Uso de la CLI standalone (`FunshiAssets`)

### 2.1 Modos de invocación

```bash
FunshiAssets help | --help
FunshiAssets version | --version
FunshiAssets --request < solicitud.json
FunshiAssets --request-file solicitud.json
```

### 2.2 Formato de solicitud y respuesta

Todas las solicitudes JSON comparten la misma estructura:

```json
{
  "command": "<nombre.comando>",
  "args": { ... }
}
```

Respuesta exitosa (código de salida `0`):

```json
{
  "ok": true,
  "result": { ... }
}
```

Respuesta de error:

```json
{
  "ok": false,
  "error": {
    "code": "<codigo_estable>",
    "message": "<descripcion legible>"
  }
}
```

### 2.3 Códigos de salida

| Código | Significado | Ejemplos |
|---|---|---|
| `0` | Operación completada correctamente | Asset creado o inspeccionado |
| `1` | Error operacional / E/S | Archivo inexistente, fallo al escribir en disco |
| `2` | Error de uso / solicitud inválida | JSON malformado, comando desconocido, parámetro inválido, archivo ya existente sin `overwrite: true` |

### 2.4 Parámetros comunes

- `output` (o alias `path`): ruta de salida o de entrada según el comando. Para `material.create` y `skybox.create` es el prefijo sin extensión.
- `overwrite`: booleano opcional (`false` por defecto). Si el archivo destino ya existe y `overwrite` es `false`, la CLI devuelve `already_exists` con código `2`.

---

## 3. Referencia de comandos JSON

### 3.1 `image.create` — Imágenes 2D en PNG

Genera un archivo PNG RGBA8 con una forma geométrica sobre un color de fondo.

| Parámetro | Tipo | Default | Descripción |
|---|---|---|---|
| `output` | string | *(requerido)* | Ruta del archivo `.png` |
| `shape` | string | `"rect"` | `rect`/`rectangulo`/`cuadrado`, `circle`/`circulo`, `triangle`/`triangulo`, `frame`/`marco`, `pacman`/`wedge`, `ring`/`anillo` |
| `width` | int | `32` | Ancho en píxeles (`1..2048`) |
| `height` | int | `width` | Alto en píxeles (`1..2048`) |
| `color` | string \| array | blanco | Nombre básico (`rojo`, `verde`, `azul`, `blanco`, `negro`, `amarillo`, `cian`, `magenta`, `naranja`, `gris`, `transparente`, o equivalentes en inglés) o `[r,g,b]` / `[r,g,b,a]` en `0..1` o `0..255` |
| `background` | string \| array | transparente | Color de fondo en el mismo formato que `color` |
| `borderPx` | int | `0` | Grosor en píxeles para `frame` y `ring` (`0` = automático) |
| `mouthAngle` | float | `55.0` | Ángulo de apertura en grados para `pacman` |
| `overwrite` | bool | `false` | Reemplazar si existe |

Ejemplo:

```bash
echo '{
  "command": "image.create",
  "args": {
    "output": "/tmp/moneda.png",
    "shape": "ring",
    "width": 64,
    "borderPx": 8,
    "color": [1.0, 0.85, 0.15, 1.0],
    "overwrite": true
  }
}' | ./build/FunshiAssets --request
```

### 3.2 `image.info` — Inspección textual de imágenes

Analiza cualquier imagen soportada por `stb_image` (`.png`, `.jpg`, `.tga`, `.bmp`, etc.) y devuelve dimensiones, canales, alfa, color promedio con nombre, paleta dominante, bounding box opaco (`opaqueBounds`) y una vista ASCII (`preview`).

```bash
echo '{"command":"image.info","args":{"output":"/tmp/moneda.png"}}' \
  | ./build/FunshiAssets --request
```

### 3.3 `texture.create` — Texturas difusas procedurales

Genera una textura tileable RGBA8 en PNG.

| Parámetro | Tipo | Default | Descripción |
|---|---|---|---|
| `output` | string | *(requerido)* | Ruta del `.png` |
| `pattern` | string | `"sandstone"` | `sandstone`/`arenisca`/`dust`/`arena`, `brick`/`ladrillo`, `wood_crate`/`caja_madera`/`crate`, `concrete`/`concreto`/`asphalt`/`stone`, `metal`/`steel`/`acero`, `bombsite_a`/`sitio_a`, `bombsite_b`/`sitio_b`, `grid`/`rejilla`, `camo`/`camuflaje` |
| `width` | int | `256` | Ancho (`1..2048`) |
| `height` | int | `width` | Alto (`1..2048`) |
| `color` | string \| array | arenisca | Color base |
| `accentColor` | string \| array | derivado de `color` | Color secundario / juntas / vetas |
| `seed` | uint | `1337` | Semilla determinista |
| `overwrite` | bool | `false` | Reemplazar si existe |

### 3.4 `material.create` — Paquetes PBR completos

Genera tres archivos PNG coherentes a partir del mismo campo de altura procedural:
- `<output>_diffuse.png`
- `<output>_normal.png` (mapa normal en espacio tangente)
- `<output>_specular.png` (mapa especular)

| Parámetro | Tipo | Default | Descripción |
|---|---|---|---|
| `output` | string | *(requerido)* | Prefijo de salida sin extensión |
| `pattern` | string | `"sandstone"` | Mismos patrones que `texture.create` |
| `width` | int | `256` | Ancho (`16..2048`) |
| `height` | int | `width` | Alto (`16..2048`) |
| `color` | string \| array | arenisca | Color base |
| `accentColor` | string \| array | derivado | Color de acento |
| `normalStrength` | float | `3.0` | Intensidad del relieve en el mapa normal (`0.2..12.0`) |
| `seed` | uint | `1337` | Semilla determinista |
| `overwrite` | bool | `false` | Reemplazar si existe |

### 3.5 `skybox.create` — Cubemaps Skybox de 6 caras

Genera 6 caras PNG sin costuras proyectadas desde una dirección 3D continua:
`<output>_px.png`, `_nx.png`, `_py.png`, `_ny.png`, `_pz.png`, `_nz.png`.

| Parámetro | Tipo | Default | Descripción |
|---|---|---|---|
| `output` | string | *(requerido)* | Prefijo de salida sin extensión |
| `preset` | string | `"desert"` | `desert`/`desierto`, `dusk`/`atardecer`, `day`/`dia`, `night`/`noche` |
| `size` | int | `256` | Lado de cada cara (`16..2048`) |
| `overwrite` | bool | `false` | Reemplazar si existe |

### 3.6 `mesh.create` — Mallas 3D paramétricas (`.obj`)

Genera un archivo Wavefront `.obj` con posiciones (`v`), coordenadas UV (`vt`), normales suaves o planas (`vn`) y grupos de material opcionales (`usemtl`).

Acepta una primitiva individual en la raíz de `args` o una composición multi-parte mediante el arreglo `parts`.

#### Primitivas soportadas

| Primitiva | Alias | Parámetros específicos |
|---|---|---|
| `box` | `cube`, `cubo` | `size`/`scale`, `uvWorldScale` |
| `tapered_box` | `trapezoid`, `torso` | `topScale` (número o `[tx, tz]`) |
| `ramp` | `wedge`, `rampa` | `size`/`scale`, `uvWorldScale` |
| `cylinder` | `cilindro` | `segments` (default `16`) |
| `frustum` | `cono_truncado` | `topScale` (default `0.65`), `segments` |
| `cone` | `cono` | `segments` |
| `dome` | `hemisphere`, `domo`, `casco` | `segments` |
| `sphere` | `esfera` | `segments` |
| `capsule` | `capsula` | `segments` |
| `loft` | `lathe`, `cuerpo` | `rings`: lista de ≥ 2 anillos (`pos` o `cx`/`y`/`cz`, `r` o `rx`/`rz`/`frontZ`/`backZ`), `capStart`, `capEnd`, `segments` |
| `limb` | `extremidad`, `segmento` | `from`: `[x,y,z]`, `to`: `[x,y,z]`, `startRadius`, `midRadius`, `endRadius` (escalar o `[rx, rz]`), `caps`, `segments` |
| `arch` | `arco` | `size`/`scale` (compone 2 pilares + dintel), `uvWorldScale` |

#### Parámetros comunes por parte

- `position` / `pos`: `[x, y, z]`
- `rotation` / `rot`: `[rx, ry, rz]` en grados
- `size` / `scale`: `[sx, sy, sz]`
- `uvScale`: `[su, sv]`
- `uvWorldScale`: booleano (`false` por defecto)
- `material`: nombre de grupo `usemtl` opcional

Ejemplo multi-parte:

```bash
echo '{
  "command": "mesh.create",
  "args": {
    "output": "/tmp/portal.obj",
    "overwrite": true,
    "parts": [
      {"primitive": "arch", "size": [4, 3, 0.8], "position": [0, 1.5, 0], "material": "piedra"},
      {"primitive": "cylinder", "size": [0.4, 3.2, 0.4], "position": [-2.2, 1.6, 0], "material": "metal"},
      {"primitive": "cylinder", "size": [0.4, 3.2, 0.4], "position": [2.2, 1.6, 0], "material": "metal"}
    ]
  }
}' | ./build/FunshiAssets --request
```

### 3.7 `sound.create` y `sound.info` — Efectos de sonido WAV

`sound.create` sintetiza un archivo WAV PCM de 16 bits mono con ataque y caída suaves (anti-clic).

| Parámetro | Tipo | Default | Descripción |
|---|---|---|---|
| `output` | string | *(requerido)* | Ruta del `.wav` |
| `wave` | string | `"sine"` | `sine`/`seno`, `square`/`cuadrada`, `triangle`/`triangular`, `saw`/`sierra`, `noise`/`ruido` |
| `frequency` | double | `440.0` | Frecuencia inicial en Hz (`20..20000`) |
| `frequencyEnd` | double | `0.0` | Frecuencia final para barrido (`0` = tono fijo) |
| `duration` | double | `0.2` | Duración en segundos (`0.01..30.0`) |
| `volume` | double | `0.6` | Amplitud (`0..1`) |
| `sampleRate` | int | `22050` | Frecuencia de muestreo (`8000..96000`) |

`sound.info` inspecciona un WAV PCM y devuelve `format`, `sampleRate`, `channels`, `bitsPerSample`, `durationSeconds`, `peak`, `rms`, `silent` y `envelope` (20 dígitos `0..9` a lo largo de la duración).

### 3.8 `music.create` — Sintetizador musical multi-instrumento

Genera un `.wav` PCM de 16 bits mono secuenciado en pasos de semicorchea (16 pasos por compás).

| Parámetro | Tipo | Default | Descripción |
|---|---|---|---|
| `output` | string | *(requerido)* | Ruta del `.wav` |
| `bpm` | double | `120.0` | Tempo (`40..240`) |
| `bars` | int | deducido | Cantidad de compases de 16 pasos |
| `sampleRate` | int | `22050` | Frecuencia de muestreo (`11025..44100`) |
| `tracks` | array | *(requerido)* | Lista de pistas con `instrument`, `volume`, `pattern` (ej. `"x...x..."`) y/o `notes` (`[{step, note, len, vel}]`, opcional `repeatSteps`) |

Instrumentos soportados:
`kick`/`bombo`, `snare`/`caja`, `hihat`/`hat`/`platillo`, `bass`/`bajo`, `guitar`/`guitarra`, `synth_lead`/`lead`/`synth`, `pad`/`strings`/`cuerdas`, `brass`/`metales`/`horn`, `piano`/`keys`, `bell`/`campana`/`pluck`.

### 3.9 `terrain.generate`, `terrain.info` y `terrain.resize` — Terrenos procedurales (`.ftern`)

`terrain.generate` ejecuta la tubería completa de generación de terrenos estilo Unity: ruido fractal (`fBm` + `Ridged Multifractal` de Musgrave + `Domain Warping` de Quilez) → erosión térmica por ángulo de talud → erosión hidráulica por gotas (Beyer 2015) → auto-splatmap RGBA8 normalizado y máscara de vegetación, empaquetado en formato binario `.ftern` comprimido con `miniz`.

Tanto la resolución ($2^n + 1$ entre `33` y `4097`) como el tamaño en metros (`worldSize`) y el tamaño de chunk (`chunkSize`) son totalmente configurables por proyecto y pueden modificarse posteriormente con `terrain.resize`.

| Parámetro | Tipo | Default | Descripción |
|---|---|---|---|
| `output` | string | *(requerido)* | Ruta del archivo `.ftern` |
| `preset` | string | `"montanas"` | `montanas`/`mountains`, `islas`/`island`, `desierto`/`desert`, `meseta`/`canyon`, `colinas`/`hills`, `volcan`/`volcano`, `plano`/`flat` |
| `resolution` | int | `257` | Resolución $2^n+1$ (`33`, `65`, `129`, `257`, `513`, `1025`, `2049`, `4097`) |
| `worldSize` | array[3] | `[256, 60, 256]` | Dimensiones `[anchoX, alturaMaxY, largoZ]` en metros |
| `splatResolution` | int | `resolution - 1` | Resolución del auto-splatmap RGBA8 |
| `chunkSize` | int | `64` | Tamaño de chunk para subdivisión de colisión/LOD |
| `seed` | uint | `1337` | Semilla determinista |
| `octaves`, `frequency`, `lacunarity`, `persistence` | number | según preset | Parámetros de ruido fractal |
| `ridgedMix`, `warpStrength`, `terraces`, `islandMask` | mixed | según preset | Crestas afiladas, deformación de dominio, terrazas y caída radial de isla |
| `thermalIterations`, `talusAngle` | number | `10`, `0.55` | Parámetros de erosión térmica |
| `droplets`, `erosionRadius` | int | `25000`, `3` | Gotas de erosión hidráulica y radio de pincel |
| `sandHeight`, `snowHeight`, `rockSlope` | float | `0.22`, `0.76`, `0.40` | Umbrales de auto-splatmap (R=pasto, G=roca, B=arena/cauce, A=nieve) |
| `previewPng`, `splatmapPng`, `heightmapPng`, `raw16` | string | *(opcional)* | Rutas adicionales para exportar vistas PNG o heightmap RAW 16-bit |
| `overwrite` | bool | `false` | Reemplazar si existe |

Ejemplo:

```bash
echo '{
  "command": "terrain.generate",
  "args": {
    "output": "/tmp/valle.ftern",
    "preset": "montanas",
    "resolution": 257,
    "worldSize": [256, 60, 256],
    "chunkSize": 64,
    "droplets": 25000,
    "previewPng": "/tmp/valle_preview.png",
    "overwrite": true
  }
}' | ./build/FunshiAssets --request
```

`terrain.info` lee un `.ftern` y devuelve resolución, tamaño en mundo, cantidad de chunks, rango de alturas, conteo de huecos, canales del splatmap (`splatChannels`) y porcentajes de cobertura por capa (`grass`, `rock`, `sand`, `snow` y, si el editor agregó capas, `layer4`, `layer5`, …). Un `.ftern` con más de 4 canales se escribe como versión 2; con 4 sigue siendo versión 1. `terrain.resize` recibe `input`, `output` y `resolution` para re-muestrear bilinealmente un terreno existente a otra resolución válida $2^n + 1$.

---

## 4. Uso desde C++ (`FunshiEngine::Assets`)

### 4.1 Incluir en CMake

```cmake
add_subdirectory(extern/FunshiEngineAssets EXCLUDE_FROM_ALL)
target_link_libraries(mi_app PRIVATE FunshiEngine::Assets)
```

### 4.2 Ejemplo en código C++17

```cpp
#include "funshi_assets/FunshiAssets.h"

int main() {
    std::string error;
    funshi::assets::PaqueteMaterialPbr pbr;
    funshi::assets::crearPaqueteMaterialPbr(
        "Texturas/muro_ladrillo",
        256, 256,
        funshi::assets::PatronTextura::Ladrillo,
        {0.72f, 0.34f, 0.26f, 1.0f},
        {0.48f, 0.45f, 0.42f, 1.0f},
        3.5f,
        pbr,
        error,
        1337u
    );
}
```

Para facilitar la integración progresiva con código existente del ecosistema, cada cabecera expone también el alias de namespace `funshi::recursos` apuntando a `funshi::assets`.
