cmake_minimum_required(VERSION 3.15)

project(FunshiEngineAssets VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Detecta si se esta compilando embebido dentro de otro repo (CLI / Motor).
set(_funshi_assets_es_raiz OFF)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(_funshi_assets_es_raiz ON)
endif()

option(FUNSHI_ASSETS_BUILD_CLI "Compilar el binario CLI standalone de generacion de assets" ${_funshi_assets_es_raiz})
option(FUNSHI_ASSETS_BUILD_TESTS "Compilar las pruebas unitarias de FunshiEngineAssets" ${_funshi_assets_es_raiz})
option(FUNSHI_ASSETS_ENABLE_AI "Habilitar backends pesados o asistidos por IA" OFF)

# Evita simbolos duplicados si el proyecto padre ya enlaza funshi_engine (que incluye stb_image_impl).
set(_funshi_assets_stb_default ON)
if(TARGET funshi_engine)
    set(_funshi_assets_stb_default OFF)
endif()
option(FUNSHI_ASSETS_BUNDLE_STB_IMPL "Compilar la implementacion de stb_image dentro de funshi_assets" ${_funshi_assets_stb_default})

# miniz: reutiliza el target del motor si ya existe en el arbol padre.
option(FUNSHI_ASSETS_BUNDLE_MINIZ "Compilar miniz dentro de funshi_assets si funshi_miniz no existe" ON)
if(TARGET funshi_miniz)
    set(_funshi_assets_miniz_target funshi_miniz)
elseif(FUNSHI_ASSETS_BUNDLE_MINIZ)
    add_library(funshi_assets_miniz STATIC
        extern/miniz/miniz.c
        extern/miniz/miniz_tdef.c
        extern/miniz/miniz_tinfl.c
        extern/miniz/miniz_zip.c
    )
    target_include_directories(funshi_assets_miniz PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/extern>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/extern/miniz>
    )
    set(_funshi_assets_miniz_target funshi_assets_miniz)
else()
    set(_funshi_assets_miniz_target "")
endif()

set(FUNSHI_ASSETS_SOURCES
    src/imagenes/ImagenesAsset.cpp
    src/imagenes/PixelArtAsset.cpp
    src/ecosistema/RegistroAssets.cpp
    src/ia/IaAssetsBridge.cpp
    src/texturas/TexturasProcedurales.cpp
    src/mallas/GeneradorMallas.cpp
    src/audio/SonidosAsset.cpp
    src/audio/MusicaAsset.cpp
    src/terreno/RuidoTerreno.cpp
    src/terreno/ErosionTerreno.cpp
    src/terreno/TerrenoAsset.cpp
)

if(FUNSHI_ASSETS_BUNDLE_STB_IMPL)
    list(APPEND FUNSHI_ASSETS_SOURCES extern/stb_image/stb_image_impl.cpp)
endif()

add_library(funshi_assets STATIC ${FUNSHI_ASSETS_SOURCES})
add_library(FunshiEngine::Assets ALIAS funshi_assets)

target_include_directories(funshi_assets
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/extern>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(funshi_assets PUBLIC ${_funshi_assets_miniz_target})

if(FUNSHI_ASSETS_ENABLE_AI)
    target_compile_definitions(funshi_assets PUBLIC FUNSHI_ASSETS_WITH_AI=1)
endif()

if(MSVC)
    target_compile_options(funshi_assets PRIVATE /W3)
else()
    target_compile_options(funshi_assets PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

if(FUNSHI_ASSETS_BUILD_CLI)
    add_executable(FunshiAssets src/cli/main.cpp)
    target_link_libraries(FunshiAssets PRIVATE funshi_assets)
    # Una sola fuente para la version: project(... VERSION) de arriba.
    target_compile_definitions(FunshiAssets PRIVATE
        FUNSHI_ASSETS_VERSION="${FunshiEngineAssets_VERSION}")
    if(NOT MSVC)
        target_compile_options(FunshiAssets PRIVATE -Wall -Wextra)
    endif()
endif()

if(FUNSHI_ASSETS_BUILD_TESTS)
    include(CTest)
    if(BUILD_TESTING)
        add_executable(funshi-assets-tests tests/AssetsTests.cpp)
        target_link_libraries(funshi-assets-tests PRIVATE funshi_assets)
        if(NOT MSVC)
            target_compile_options(funshi-assets-tests PRIVATE -Wall -Wextra)
        endif()
        add_test(NAME funshi-assets-tests COMMAND funshi-assets-tests)

        # Puente IA: un worker falso en C++ (corre igual en Linux y Windows)
        # hace de FunshiEngineAI --asset-worker. Con FUNSHI_ASSETS_ENABLE_AI=ON
        # se lanza como proceso real; con OFF se prueba el mensaje de error.
        add_executable(funshi-assets-fake-ai-worker tests/WorkerIaFalso.cpp)
        target_include_directories(funshi-assets-fake-ai-worker PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/extern)
        add_executable(funshi-assets-ia-tests tests/PruebasIa.cpp)
        target_link_libraries(funshi-assets-ia-tests PRIVATE funshi_assets)
        add_dependencies(funshi-assets-ia-tests funshi-assets-fake-ai-worker)
        add_test(NAME funshi-assets-ia-tests
                 COMMAND funshi-assets-ia-tests $<TARGET_FILE:funshi-assets-fake-ai-worker>)

        # CLI de punta a punta: lanza el binario FunshiAssets por la shell.
        if(TARGET FunshiAssets)
            add_executable(funshi-assets-cli-tests tests/PruebasCli.cpp)
            target_include_directories(funshi-assets-cli-tests PRIVATE
                ${CMAKE_CURRENT_SOURCE_DIR}/extern)
            add_dependencies(funshi-assets-cli-tests FunshiAssets)
            add_test(NAME funshi-assets-cli-tests
                     COMMAND funshi-assets-cli-tests $<TARGET_FILE:FunshiAssets>
                             "${FunshiEngineAssets_VERSION}")
        endif()

        if(NOT MSVC)
            foreach(_funshi_prueba funshi-assets-fake-ai-worker funshi-assets-ia-tests)
                target_compile_options(${_funshi_prueba} PRIVATE -Wall -Wextra)
            endforeach()
            if(TARGET funshi-assets-cli-tests)
                target_compile_options(funshi-assets-cli-tests PRIVATE -Wall -Wextra)
            endif()
        endif()
    endif()
endif()
