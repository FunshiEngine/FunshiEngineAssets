# Documentación — FunshiEngineAssets

Índice general de la documentación técnica y de uso de `FunshiEngineAssets`, organizada siguiendo la misma filosofía que `FunshiEngineOpenGL`.

| Documento | Tipo | Contenido |
|---|---|---|
| [MANUAL_DE_USO.md](MANUAL_DE_USO.md) | Uso | Referencia de la API C++, comandos JSON de `FunshiAssets`, parámetros, ejemplos, códigos de salida e integración CMake |
| [ARQUITECTURA.md](ARQUITECTURA.md) | Arquitectura | Capas, regla de dependencias, diseño interno de cada generador, contrato JSON, concurrencia, errores y puntos de extensión |
| [PROJECT_STRUCTURE.md](PROJECT_STRUCTURE.md) | Estructura | Árbol de archivos, responsabilidades por módulo, gestión de dependencias embebidas y relación con el ecosistema FunshiEngine |
| [uml/ArquitecturaUML.md](uml/ArquitecturaUML.md) | UML | Diagramas Mermaid de capas, componentes, secuencias de generación e integración en otros repositorios |
| [uml/DiagramaClases.md](uml/DiagramaClases.md) | UML | Diagramas Mermaid de tipos, enums, estructuras y funciones públicas por módulo |
| [FLUJO_DE_RAMAS.md](FLUJO_DE_RAMAS.md) | Proceso | Convención de ramas, pull requests y mensajes de commit |
| [DocuTecnicoBugs.md](DocuTecnicoBugs.md) | Bugs | Registro técnico de incidencias resueltas (`síntoma → causa → solución → verificación`) |

## Convenciones de documentación

- **Idioma principal**: español técnico claro y directo.
- **Fuente de verdad**: cada documento describe el comportamiento real del código compilado y probado.
- **Diagramas**: escritos en [Mermaid](https://mermaid.js.org/) directamente dentro de Markdown para visualización nativa en GitHub y editores modernos.
- **Mantenimiento**: al añadir un generador nuevo, un comando de CLI o un backend en `src/ia/`, se actualizan `ARQUITECTURA.md`, `MANUAL_DE_USO.md`, `PROJECT_STRUCTURE.md` y el diagrama afectado en `doc/uml/`.
