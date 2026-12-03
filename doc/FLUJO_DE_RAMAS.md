# Flujo de ramas — FunshiEngineAssets

Convención de ramas y pull requests para `FunshiEngineAssets`, alineada con el resto del ecosistema `FunshiEngine`.

---

## 1. Ramas principales

| Rama | Propósito |
|---|---|
| `main` | Rama estable por defecto. Siempre debe compilar (`cmake --build`) y pasar `ctest` al 100%. Los tags de versión (`v*`) se crean sobre `main`. |
| `develop` | Integración de cambios en curso antes de promover a `main` (cuando se trabajen varios frentes en paralelo). |

---

## 2. Ramas de trabajo

Son ramas temporales que se crean para una tarea concreta y se eliminan al integrarse mediante pull request:

| Prefijo | Cuándo usarla |
|---|---|
| `feature/<tema>` | Nuevo generador, nueva primitiva, nuevo comando CLI o backend en `src/ia/`. |
| `fix/<tema>` | Corrección de un error en generadores, CLI, build o pruebas. |
| `docs/<tema>` | Actualización de manuales, arquitectura o diagramas UML. |
| `personal/<usuario>/<tema>` | Rama individual de trabajo cuando varios desarrolladores colaboran sobre una misma rama de tema. |

Convenciones de nombres:
- Usar `kebab-case` en `<tema>` (ej. `feature/generador-gltf`, `fix/normal-map-bordes`, `docs/manual-audio`).
- Sin mayúsculas, sin espacios y sin acentos.

---

## 3. Commits y Pull Requests

- Seguir el formato definido en [.github/COMMIT_TEMPLATE.md](../.github/COMMIT_TEMPLATE.md):
  `<tipo>(<ámbito>): <asunto en imperativo y en minúsculas>`.
- Mantener **commits atómicos**: un cambio lógico por commit, sin mezclar código de producción con refactors no relacionados.
- Completar la plantilla [.github/PULL_REQUEST_TEMPLATE.md](../.github/PULL_REQUEST_TEMPLATE.md) al abrir una PR.
- Verificar antes de abrir o aprobar una PR:
  1. Compilación limpia (`cmake -S . -B .local/build && cmake --build .local/build`).
  2. Todas las pruebas unitarias en verde (`ctest --test-dir .local/build --output-on-failure`).
  3. Documentación actualizada si se modificó la API pública (`include/funshi_assets/`) o el contrato JSON de `FunshiAssets`.
