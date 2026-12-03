# Plantilla de mensajes de commit

Referencia de la convención de commits para `FunshiEngineAssets`.

## Formato

```text
<tipo>(<ámbito>): <asunto en imperativo y en minúsculas>
```

El ámbito es opcional. Si se omite, el asunto cierra el encabezado con dos
puntos.

```text
feat(mallas): agregar primitiva de escalera en GeneradorMallas
fix(imagenes): corregir recorte de borde en FormaImagen::Anillo
docs: actualizar ejemplos de uso de la CLI standalone
```

## Tipos admitidos

| Tipo | Cuándo usarlo |
|---|---|
| `feat` | Funcionalidad nueva. |
| `fix` | Corrección de un error. |
| `refactor` | Reestructuración sin cambiar el comportamiento. |
| `docs` | Solo documentación. |
| `test` | Solo pruebas. |
| `build` | `CMakeLists.txt`, dependencias, empaquetado. |
| `ci` | Workflows de GitHub Actions. |
| `perf` | Mejora de rendimiento. |
| `chore` | Tareas de mantenimiento que no encajan en los anteriores. |

## Ámbitos frecuentes

`imagenes`, `texturas`, `mallas`, `audio`, `ia`, `cli`, `extern`, `build`, `tests`, `docs`, `github`.

## Reglas

- **Asunto en imperativo y en minúsculas**: "agregar generador de ruido", no "Agregando generador de ruido" ni "Se agregó generador de ruido".
- **Una línea, sin punto final.** Si el cambio necesita explicación, va en el cuerpo del mensaje separado por una línea en blanco.
- **Cuerpo para el porqué, no para el qué.** El qué ya está en el diff.
- **Sin atribuciones**: nada de coautoría, firmas ni menciones a herramientas o asistentes.
- **Commits atómicos por tarea.** Si el commit mezcla dos temas sin relación, se divide en commits separados.

## Ejemplo completo

```text
fix(texturas): evitar division por cero al normalizar mapas normales

Cuando fuerzaNormal era cercana a cero en superficies lisas, el vector
normalizado producia NaN en el canal azul del mapa normal.

Se asegura una longitud minima antes de normalizar y se agrega un caso de
prueba con fuerzaNormal baja.
```
