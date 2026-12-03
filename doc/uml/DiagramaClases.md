# Diagrama de Clases y Tipos — FunshiEngineAssets

Referencia UML de los tipos públicos, enumeraciones, estructuras de datos y funciones de cada módulo en `include/funshi_assets/`.

Todos los símbolos viven en `namespace funshi::assets` y se reexportan bajo el alias compatible `namespace funshi::recursos`.

---

## 1. Módulo Imágenes (`ImagenesAsset.h`)

```mermaid
classDiagram
    class ColorRgba {
        +float r
        +float g
        +float b
        +float a
    }

    class FormaImagen {
        <<enumeration>>
        Rectangulo
        Circulo
        Triangulo
        Marco
        Pacman
        Anillo
    }

    class OpcionesFormaImagen {
        +int bordePx
        +float anguloBoca
    }

    class ImagenesAssetAPI {
        <<module>>
        +formaDesdeTexto(texto, forma) bool
        +nombreForma(forma) const char*
        +nombreColor(c) string
        +colorDesdeJson(valor, color) bool
        +guardarPngRgba(destino, ancho, alto, pixelesRgba, error) bool
        +crearImagen(destino, ancho, alto, forma, color, fondo, error, opciones) bool
        +describirImagen(archivo, error) json
    }

    ImagenesAssetAPI --> ColorRgba
    ImagenesAssetAPI --> FormaImagen
    ImagenesAssetAPI --> OpcionesFormaImagen
```

---

## 2. Módulo Texturas PBR y Skybox (`TexturasProcedurales.h`)

```mermaid
classDiagram
    class PatronTextura {
        <<enumeration>>
        Arenisca
        Ladrillo
        CajaMadera
        Concreto
        Metal
        SitioBombaA
        SitioBombaB
        Rejilla
        Camuflaje
    }

    class PaqueteMaterialPbr {
        +path diffuse
        +path normal
        +path specular
    }

    class TexturasProceduralesAPI {
        <<module>>
        +patronDesdeTexto(texto, patron) bool
        +nombrePatron(patron) const char*
        +crearTexturaProcedural(destino, ancho, alto, patron, base, acento, error, semilla) bool
        +crearPaqueteMaterialPbr(base, ancho, alto, patron, baseColor, acento, fuerzaNormal, salida, error, semilla) bool
        +crearSkyboxCubemap(prefijo, lado, preset, carasSalida, error) bool
    }

    class ColorRgba {
        +float r
        +float g
        +float b
        +float a
    }

    TexturasProceduralesAPI --> PatronTextura
    TexturasProceduralesAPI --> PaqueteMaterialPbr
    TexturasProceduralesAPI --> ColorRgba
```

---

## 3. Módulo Mallas 3D (`GeneradorMallas.h`)

```mermaid
classDiagram
    class ResumenMallaGenerada {
        +int vertices
        +int triangulos
        +int partes
    }

    class GeneradorMallasAPI {
        <<module>>
        +crearMallaObj(destino, spec, resumen, error) bool
    }

    class MallaBuilder {
        <<internal>>
        +vector pos
        +vector uv
        +vector norm
        +vector tris
    }

    GeneradorMallasAPI --> ResumenMallaGenerada
    GeneradorMallasAPI ..> MallaBuilder : usa internamente
```

---

## 4. Módulo Audio (`SonidosAsset.h` y `MusicaAsset.h`)

```mermaid
classDiagram
    class OndaSonido {
        <<enumeration>>
        Seno
        Cuadrada
        Triangular
        Sierra
        Ruido
    }

    class ParametrosSonido {
        +OndaSonido onda
        +double frecuencia
        +double frecuenciaFinal
        +double duracion
        +double volumen
        +int muestrasPorSegundo
    }

    class SonidosAssetAPI {
        <<module>>
        +ondaDesdeTexto(texto, onda) bool
        +nombreOnda(onda) const char*
        +crearSonido(destino, p, error) bool
        +describirSonido(archivo, error) json
    }

    class ResumenMusicaGenerada {
        +double duracionSegundos
        +int sampleRate
        +int pistas
        +int notas
    }

    class MusicaAssetAPI {
        <<module>>
        +crearMusicaWav(destino, spec, resumen, error) bool
    }

    ParametrosSonido --> OndaSonido
    SonidosAssetAPI --> ParametrosSonido
    MusicaAssetAPI --> ResumenMusicaGenerada
```

---

## 5. Relación entre Módulos y CLI (`FunshiAssets`)

```mermaid
classDiagram
    class FunshiAssetsCLI {
        <<executable>>
        +main(argc, argv) int
        -ejecutarSolicitud(solicitud) int
        -validarSobreescritura(ruta, args, error) bool
        -obtenerRutaSalida(args, salida, error) bool
    }

    class ImagenesAssetAPI {
        <<module>>
    }
    class TexturasProceduralesAPI {
        <<module>>
    }
    class GeneradorMallasAPI {
        <<module>>
    }
    class SonidosAssetAPI {
        <<module>>
    }
    class MusicaAssetAPI {
        <<module>>
    }

    FunshiAssetsCLI --> ImagenesAssetAPI
    FunshiAssetsCLI --> TexturasProceduralesAPI
    FunshiAssetsCLI --> GeneradorMallasAPI
    FunshiAssetsCLI --> SonidosAssetAPI
    FunshiAssetsCLI --> MusicaAssetAPI
    TexturasProceduralesAPI --> ImagenesAssetAPI : guarda PNG y usa ColorRgba
```
