# FunshiEngineAssets

Repositorio dedicado a la generacion de assets (procedurales y futuros pipelines pesados o asistidos por IA) para el ecosistema [FunshiEngine](https://github.com/FunshiEngine).

Aisla los generadores de imagenes 2D, texturas PBR, skyboxes, mallas 3D `.obj`, efectos de sonido WAV y musica procedural en una libreria C++17 independiente (`FunshiEngine::Assets`) mas una CLI standalone (`FunshiAssets`), evitando acoplar dependencias pesadas al nucleo del motor o a `FunshiEngineCLI`.

## Modulos migrados

- **Imagenes 2D** (`include/funshi_assets/ImagenesAsset.h`): generacion de formas PNG (`rect`, `circle`, `triangle`, `frame`, `pacman`, `ring`), codificacion PNG RGBA y analisis descriptivo en texto (`describirImagen`).
- **Texturas PBR y Skybox** (`include/funshi_assets/TexturasProcedurales.h`): texturas difusas procedurales (`sandstone`, `brick`, `wood_crate`, `concrete`, `metal`, `bombsite_a`, `bombsite_b`, `grid`, `camo`), paquetes PBR (`_diffuse`, `_normal`, `_specular`) y cubemaps Skybox de 6 caras (`desert`, `dusk`, `day`, `night`).
- **Mallas 3D** (`include/funshi_assets/GeneradorMallas.h`): generacion parametrica de `.obj` (`box`, `ramp`/`wedge`, `cylinder`, `capsule`, `sphere`, `arch`) y composicion multi-parte (`parts`).
- **Audio SFX** (`include/funshi_assets/SonidosAsset.h`): sintesis WAV PCM 16-bit (`sine`, `square`, `triangle`, `saw`, `noise` con barrido de frecuencia) y descripcion de envolvente (`describirSonido`).
- **Musica procedural** (`include/funshi_assets/MusicaAsset.h`): secuenciador por pasos multi-instrumento a WAV (`kick`, `snare`, `hihat`, `bass`, `guitar`, `synth_lead`, `pad`, `brass`, `piano`, `bell`).

## Estructura

```text
FunshiEngineAssets/
├── include/funshi_assets/   # Cabeceras publicas (+ FunshiAssets.h umbrella)
├── src/
│   ├── imagenes/            # ImagenesAsset.cpp
│   ├── texturas/            # TexturasProcedurales.cpp
│   ├── mallas/              # GeneradorMallas.cpp
│   ├── audio/               # SonidosAsset.cpp, MusicaAsset.cpp
│   ├── ia/                  # Reservado para backends pesados / IA
│   └── cli/                 # Ejecutable standalone FunshiAssets
├── extern/                  # Dependencias minimas (miniz, stb_image, nlohmann/json)
├── tests/                   # Pruebas unitarias (CTest)
└── doc/                     # Documentacion tecnica
```

## Compilacion y pruebas

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
ctest --test-dir build --output-on-failure
```

## Uso de la CLI standalone

```bash
./build/FunshiAssets help
./build/FunshiAssets version

echo '{"command":"mesh.create","args":{"output":"/tmp/caja.obj","primitive":"box","size":[2,1,2],"overwrite":true}}' \
  | ./build/FunshiAssets --request
```

Comandos soportados: `image.create`, `image.info`, `texture.create`, `material.create`, `skybox.create`, `mesh.create`, `sound.create`, `sound.info`, `music.create`, `version`, `help`.

## Integracion en otros repos (CMake)

```cmake
add_subdirectory(extern/FunshiEngineAssets EXCLUDE_FROM_ALL)
target_link_libraries(mi_target PRIVATE FunshiEngine::Assets)
```

Si el proyecto padre ya define `funshi_miniz` y/o `funshi_engine` (como `FunshiEngineCLI` o `FunshiEngineOpenGL`), `CMakeLists.txt` detecta esos targets automaticamente para evitar simbolos duplicados de `miniz` y `stb_image`. Ademas, el namespace `funshi::recursos` se mantiene como alias compatible de `funshi::assets` para facilitar la transicion.

## Licencia

Apache License 2.0. Ver [LICENSE](LICENSE).
