# Avisos de terceros (Third-Party Notices)

Este repositorio integra bibliotecas de terceros. **No están cubiertas por la
Apache License 2.0 del proyecto** (ver [LICENSE](LICENSE) y [NOTICE](NOTICE)):
conservan sus licencias originales, que se resumen a continuación junto a su
ubicación.

| Componente | Ubicación | Licencia | Titular |
|---|---|---|---|
| miniz | `extern/miniz/` | MIT | Rich Geldreich y colaboradores |
| nlohmann/json v3.11.3 | `extern/nlohmann/json.hpp` | MIT (SPDX en cabecera) | Copyright (c) 2013-2023 Niels Lohmann |
| stb_image | `extern/stb_image/` | Dominio público (dual MIT) | Sean Barrett |

## Textos de licencia

### MIT (miniz, nlohmann/json)

> Permission is hereby granted, free of charge, to any person obtaining a copy
> of this software and associated documentation files (the "Software"), to deal
> in the Software without restriction, including without limitation the rights
> to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
> copies of the Software, and to permit persons to whom the Software is
> furnished to do so, subject to the following conditions:
>
> The above copyright notice and this permission notice shall be included in all
> copies or substantial portions of the Software.
>
> THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
> IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
> FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
> AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
> LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
> OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
> SOFTWARE.

- **miniz**: compresión DEFLATE/zlib utilizada para codificación PNG sin dependencias externas del sistema. Proyecto: https://github.com/richgel999/miniz
- **nlohmann/json**: cabecera *single-header* con `SPDX-License-Identifier: MIT` y `SPDX-FileCopyrightText: 2013-2023 Niels Lohmann`. Proyecto: https://github.com/nlohmann/json

### stb_image

> stb_image - public domain image loader - http://nothings.org/stb_image.h
> no warranty implied; use at your own risk

Dominio público. El autor ofrece además la opción de usarlo bajo licencia MIT
si el dominio público no aplica en tu jurisdicción (ver cabecera de
`extern/stb_image/stb_image.h`).
