# Registro técnico de bugs — FunshiEngineAssets

Bitácora técnica de incidencias detectadas y resueltas en `FunshiEngineAssets`, siguiendo la misma disciplina de registro del ecosistema `FunshiEngine`: documentar el síntoma observado, la causa raíz real en el código, la solución aplicada y la prueba que previene regresiones.

---

## Plantilla de entrada

Al registrar una incidencia resuelta, añadir una nueva sección al principio de la lista con esta estructura:

```markdown
### [AAAA-MM-DD] Título breve del bug (`ámbito`)

- **Síntoma**: qué fallaba y cómo se manifestaba (salida incorrecta, crash, error de enlace, etc.).
- **Causa raíz**: origen exacto en el archivo y función correspondiente.
- **Solución**: cambio puntual aplicado.
- **Verificación**: caso agregado en `tests/AssetsTests.cpp` o prueba de compilación/CLI ejecutada.
```

---

## Incidencias registradas

### [2026-12-02] Prevención de símbolos duplicados al embeber `FunshiEngineAssets` junto a `funshi_engine` (`build`)

- **Síntoma**: al enlazar `funshi_assets` dentro de repositorios consumidores (`FunshiEngineCLI` / `FunshiEngineOpenGL`) que ya compilan `funshi_miniz` y `stb_image_impl.cpp`, una compilación incondicional de `extern/miniz/` y `extern/stb_image/stb_image_impl.cpp` provocaría definiciones múltiples en tiempo de enlace.
- **Causa raíz**: tanto `FunshiEngineOpenGL` como `FunshiEngineAssets` necesitan `miniz` y `stb_image` para funcionar de forma autónoma.
- **Solución**: en `CMakeLists.txt` se agregó detección automática de `TARGET funshi_miniz` (reutilizándolo cuando existe en el árbol padre) y la opción `FUNSHI_ASSETS_BUNDLE_STB_IMPL` con valor por defecto `OFF` cuando existe `TARGET funshi_engine` y `ON` en compilaciones standalone.
- **Verificación**: compilación standalone completa (`libfunshi_assets.a`, `FunshiAssets`, `funshi-assets-tests`) y ejecución de `ctest` al 100% (1/1 passed).
