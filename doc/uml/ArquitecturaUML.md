# Arquitectura UML — FunshiEngineAssets

Documentación de arquitectura en formato UML de `FunshiEngineAssets`.

Convenciones:
- **Idioma**: español (idioma principal del repositorio)
- **Formato**: Mermaid (diagramas directamente en Markdown)
- **Relaciones**: `..|>` implementación, `--` asociación, `*--` composición, `-->` dependencia

---

## 1. Diagrama de Capas y Arquitectura General

```mermaid
flowchart TD
    subgraph CONSUMIDORES ["Consumidores del ecosistema"]
        direction LR
        CLI["FunshiAssets (src/cli/main.cpp)"]
        FCLI["FunshiEngineCLI"]
        FGL["FunshiEngineOpenGL / Vulkan"]
    end

    subgraph API ["API Pública C++17 (include/funshi_assets/)"]
        direction LR
        UMB["FunshiAssets.h"]
        HIMG["ImagenesAsset.h"]
        HTEX["TexturasProcedurales.h"]
        HMESH["GeneradorMallas.h"]
        HSND["SonidosAsset.h"]
        HMUS["MusicaAsset.h"]
        HTER["TerrenoAsset.h"]
    end

    subgraph MODULOS ["Generadores e Inspección (src/)"]
        direction LR
        IMG["imagenes/ImagenesAsset.cpp"]
        TEX["texturas/TexturasProcedurales.cpp"]
        MESH["mallas/GeneradorMallas.cpp"]
        SND["audio/SonidosAsset.cpp"]
        MUS["audio/MusicaAsset.cpp"]
        TER["terreno/ (Ruido + Erosion + Codec .ftern)"]
        IA["ia/ (opcional FUNSHI_ASSETS_ENABLE_AI)"]
    end

    subgraph BASE ["Dependencias mínimas (extern/ + STL)"]
        direction LR
        MINIZ["miniz (DEFLATE/PNG)"]
        STB["stb_image (decodificación)"]
        JSON["nlohmann/json"]
        STL["C++17 STL / filesystem"]
    end

    CLI --> API
    FCLI --> API
    FGL --> API

    UMB --> HIMG
    UMB --> HTEX
    UMB --> HMESH
    UMB --> HSND
    UMB --> HMUS
    UMB --> HTER

    HIMG --> IMG
    HTEX --> TEX
    HMESH --> MESH
    HSND --> SND
    HMUS --> MUS
    HTER --> TER

    TEX --> IMG
    TER --> IMG
    TER --> MINIZ
    TER --> JSON
    IMG --> MINIZ
    IMG --> STB
    IMG --> JSON
    MESH --> JSON
    SND --> JSON
    MUS --> JSON
    MODULOS --> STL
```

---

## 2. Diagrama de Despliegue e Integración CMake

```mermaid
flowchart LR
    subgraph STANDALONE ["Modo Standalone"]
        direction TB
        LIB1["funshi_assets (STATIC)"]
        MINIZ1["funshi_assets_miniz (STATIC)"]
        STB1["stb_image_impl.cpp"]
        BIN1["FunshiAssets (CLI)"]
        TST1["funshi-assets-tests (CTest)"]

        LIB1 --> MINIZ1
        LIB1 --> STB1
        BIN1 --> LIB1
        TST1 --> LIB1
    end

    subgraph EMBEBIDO ["Modo Embebido (FunshiEngineCLI / FunshiEngineOpenGL)"]
        direction TB
        PARENT["Proyecto Padre"]
        ENG["funshi_engine (provee stb_image_impl)"]
        ENGMINIZ["funshi_miniz"]
        LIB2["FunshiEngine::Assets (funshi_assets)"]

        PARENT --> ENG
        PARENT --> LIB2
        LIB2 --> ENGMINIZ
    end
```

---

## 3. Diagramas de Secuencia

### 3.1 Petición JSON en la CLI standalone (`FunshiAssets`)

```mermaid
sequenceDiagram
    actor Usuario as Usuario / Script / Agente
    participant Main as "src/cli/main.cpp"
    participant API as "funshi::assets"
    participant FS as "Sistema de archivos"

    Usuario->>Main: JSON via --request o --request-file
    Main->>Main: parsear JSON y validar command/args
    alt JSON invalido o comando desconocido
        Main-->>Usuario: {"ok": false, "error": {...}} (exit 2)
    else Comando valido
        Main->>FS: verificar existencia si overwrite == false
        alt Ya existe sin overwrite
            Main-->>Usuario: {"ok": false, "error": {"code": "already_exists"}} (exit 2)
        else Permitido
            Main->>API: invocar generador o inspector
            API->>FS: escribir (.png / .obj / .wav) o leer archivo
            API-->>Main: bool + resumen / error
            Main-->>Usuario: {"ok": true, "result": {...}} (exit 0)
        end
    end
```

### 3.2 Generación de paquete PBR (`crearPaqueteMaterialPbr`)

```mermaid
sequenceDiagram
    participant Caller as Consumidor
    participant Tex as TexturasProcedurales
    participant Img as ImagenesAsset
    participant Miniz as miniz

    Caller->>Tex: crearPaqueteMaterialPbr(base, w, h, patron, colores, fuerzaNormal, seed)
    Tex->>Tex: evaluar campo de altura y color por patron + semilla
    Tex->>Tex: derivar mapa normal (gradientes) y mapa especular
    Tex->>Img: guardarPngRgba(base_diffuse.png, rgbaDiffuse)
    Img->>Miniz: mz_compress(IDAT)
    Tex->>Img: guardarPngRgba(base_normal.png, rgbaNormal)
    Img->>Miniz: mz_compress(IDAT)
    Tex->>Img: guardarPngRgba(base_specular.png, rgbaSpecular)
    Img->>Miniz: mz_compress(IDAT)
    Tex-->>Caller: true + PaqueteMaterialPbr
```

### 3.3 Composición multi-parte de malla 3D (`crearMallaObj`)

```mermaid
sequenceDiagram
    participant Caller as Consumidor
    participant Mesh as GeneradorMallas
    participant Builder as MallaBuilder
    participant FS as "Archivo .obj"

    Caller->>Mesh: crearMallaObj(destino, specJson)
    loop Por cada parte en spec["parts"] (o raiz)
        Mesh->>Mesh: construir primitiva en MallaBuilder local
        Mesh->>Builder: transformarYAnexar(pos, rot, scale, material)
    end
    Mesh->>FS: escribir vertices (v), UVs (vt), normales (vn), usemtl y caras (f)
    Mesh-->>Caller: true + ResumenMallaGenerada(vertices, triangulos, partes)
```

### 3.4 Síntesis musical multi-pista (`crearMusicaWav`)

```mermaid
sequenceDiagram
    participant Caller as Consumidor
    participant Mus as MusicaAsset
    participant Mix as "Buffer PCM float"
    participant FS as "Archivo .wav"

    Caller->>Mus: crearMusicaWav(destino, specJson)
    Mus->>Mus: calcular duracion total (bpm, bars, sampleRate)
    loop Por cada pista en spec["tracks"]
        Mus->>Mus: expandir pattern y/o notes (+ repeatSteps)
        Mus->>Mix: sintetizar instrumento (ADSR + osciladores) y mezclar
    end
    Mus->>Mix: aplicar limitacion suave (tanh) y convertir a PCM 16-bit
    Mus->>FS: escribir cabecera RIFF/WAVE + muestras
    Mus-->>Caller: true + ResumenMusicaGenerada
```
