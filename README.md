# FunshiEngineAssets

<div align="center">
  <strong>Librería y herramienta de generación de assets del ecosistema FunshiEngine</strong>
  <br/>
  Escrito en C++17 · Sin dependencias gráficas ni del motor · Librería estática + CLI JSON
</div>

---

`FunshiEngineAssets` centraliza la generación e inspección de recursos del ecosistema [FunshiEngine](https://github.com/FunshiEngine): imágenes 2D en PNG, texturas procedurales y paquetes PBR, cubemaps de Skybox, mallas 3D paramétricas en `.obj`, terrenos procedurales con erosión física (`.ftern`), efectos de sonido WAV y síntesis musical multi-pista.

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
| `FUNSHI_ASSETS_ENABLE_AI` | `OFF` | Habilitar futuros backends pesados o asistidos por IA |
| `FUNSHI_ASSETS_BUNDLE_STB_IMPL` | `ON` (`OFF` si existe `funshi_engine`) | Compilar `stb_image_impl.cpp` dentro de `funshi_assets` |

---

## Ejecución rápida (CLI standalone)

```bash
./build/FunshiAssets help
./build/FunshiAssets version

# Generar una malla 3D .obj
echo '{"command":"mesh.create","args":{"output":"/tmp/caja.obj","primitive":"box","size":[2,1,2],"overwrite":true}}' \
  | ./build/FunshiAssets --request

# Generar un sprite PNG circular e inspeccionarlo
echo '{"command":"image.create","args":{"output":"/tmp/pelota.png","shape":"circle","width":32,"color":"rojo","overwrite":true}}' \
  | ./build/FunshiAssets --request
```

---

## Pruebas

```bash
ctest --test-dir build --output-on-failure
```

Ejecuta `funshi-assets-tests`, que valida generación e inspección de imágenes PNG, compatibilidad de namespace, texturas procedurales, paquetes PBR, skybox de 6 caras, mallas simples y multi-parte, síntesis WAV de efectos y secuenciador musical.

---

## Integración en otros repositorios (CMake)

```cmake
add_subdirectory(extern/FunshiEngineAssets EXCLUDE_FROM_ALL)
target_link_libraries(mi_target PRIVATE FunshiEngine::Assets)
```

Si el repositorio padre ya define `funshi_miniz` o `funshi_engine` (como `FunshiEngineCLI` o `FunshiEngineOpenGL`), `CMakeLists.txt` detecta esos targets automáticamente para evitar símbolos duplicados de `miniz` y `stb_image`.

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
