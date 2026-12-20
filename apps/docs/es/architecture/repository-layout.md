# Estructura del repositorio

El repositorio es un monorepo al estilo de Turborepo con tres carpetas en la raíz. **`apps/`** tiene lo que se
ejecuta o se despliega (el juego, las herramientas, el sitio de documentación), **`packages/`** tiene las
librerías y los datos propios (motor, juego, las librerías que comparten las apps, los paquetes de contenido, el
soporte de tests compartido y las herramientas de build) y **`vendors/`** tiene solo código de terceros. En la raíz
quedan solo los archivos de configuración del repositorio. Cada paquete es autocontenido: su `CMakeLists.txt`, su
código, sus tests y un README que dice qué es, de qué depende y cómo compilarlo o probarlo solo
(`packages/tooling/dev.sh build --filter <paquete>`, ver [puesta en marcha](../getting-started/setup.md#compilar-y-probar-un-paquete)).

```
dw-engine/
├─ apps/                    lo que se ejecuta (modules/apps/)
│  ├─ game/                 dwe-game, el ejecutable del juego
│  ├─ dwx/                  extract · validate · cook · pack · export-images · evolution-guide · upscale
│  ├─ sim/                  dwe-sim: simulaciones de balance sin gráficos
│  └─ docs/                 esta documentación: el sitio de VitePress (dev.sh docs) y la página de cada módulo (modules/)
├─ packages/                librerías, agrupadas por capa
│  ├─ engine/               módulos del motor (modules/engine/)
│  │  ├─ core/              Result, log, YAML, JSON Schema, matemáticas
│  │  ├─ platform/          ventana, eventos y mandos (SDL3)
│  │  ├─ net/               WebRTC, canal fiable, lockstep y cliente de señalización
│  │  ├─ rhi/               el único que habla con Vulkan; shaders/ tiene los módulos de Slang compartidos
│  │  ├─ render/
│  │  ├─ audio/
│  │  ├─ input/             acciones, nunca teclas
│  │  ├─ assets/            paquetes, VFS, ids y tablas
│  │  ├─ animation/         clips de los modelos: poses, bucles, movimiento raíz
│  │  ├─ scene/             entidades y componentes (EnTT)
│  │  ├─ script/            Lua y la API de los mods
│  │  ├─ ui/                RmlUi con su lógica en Lua
│  │  ├─ localization/      textos en el idioma del jugador
│  │  ├─ signs/             carteles de los mapas traducidos
│  │  ├─ video/             películas
│  │  ├─ debug/             consola y paneles de desarrollo (Dear ImGui)
│  │  └─ ruleset/           formato de ruleset, estrategias por nombre y reloj de juego
│  ├─ game/                 reglas del juego (modules/game/)
│  │  ├─ partner/           cuidado, vida, entrenamiento
│  │  ├─ evolution/
│  │  ├─ battle/
│  │  ├─ field/             movimiento, colisión, warps, seguimiento del partner
│  │  ├─ inventory/         bolsa, dinero, uso de objetos y tiendas
│  │  ├─ fishing/ · weather/ · gym/ · tournament/ · curling/
│  │  ├─ versus/            el versus en línea entre dos máquinas
│  │  ├─ story/             estado de la historia y scripts de eventos
│  │  └─ save/              partidas guardadas: ranuras, autoguardado y migraciones
│  ├─ session/              la partida: junta los sistemas de packages/game/, sin ventana
│  ├─ screens/              modelos de vista de las pantallas
│  ├─ content/              cómo montan los paquetes el juego y dwe-sim: la librería C++ (src/, tests/)
│  │  │                     y los datos que monta, separados de la librería
│  │  ├─ schemas/           JSON Schema de cada tipo de documento
│  │  ├─ packs/             paquetes en texto del equipo: game (datos, rulesets, UI y Lua) y es-translation
│  │  ├─ enhance/           recetas de escalado de imágenes (dwx extract y dwx upscale)
│  │  ├─ ui_original/       las imágenes de la interfaz original, agrandadas por dwx upscale
│  │  └─ examples/          addons de UI de ejemplo (ui-addons/)
│  ├─ formats/              lectores de los formatos del disco original: imágenes, modelos, mapas, audio, vídeo,
│  │                        scripts (solo los usa dwx)
│  ├─ testing/              lo que comparten los tests, fuera de todo paquete
│  │  ├─ autotest/          rutas que juegan el juego de verdad (y training/, la comprobación del entrenamiento)
│  │  ├─ mods/              paquetes sintéticos para los tests de mods
│  │  └─ support/           lo que comparten los tests de todos los módulos (main.cpp es su entrada de doctest)
│  └─ tooling/              el build y el CI
│     ├─ dev.sh             la entrada de todo el desarrollo (image, build, test, run, docs, packages…)
│     ├─ cmake/             funciones propias: dwe_add_module, dwe_add_shaders, warnings, sanitizers
│     │  └─ toolchains/     compilador y biblioteca estándar de cada plataforma
│     ├─ triplets/          triplets propios de vcpkg (dependencias con Clang y libc++)
│     ├─ ci/ · hooks/ · style/  los chequeos y el lint del CI, los hooks de git, los formateadores
│     ├─ android/           el build de Android y su manifiesto de vcpkg
│     └─ …                  packages.py (los paquetes y lo que afecta un cambio), gate.sh, training-check.sh,
│                           el empaquetado (package_*.sh, package/) y la publicación (release_local.sh)
├─ vendors/                 solo código de terceros, no propio
│  ├─ cgltf/                envoltorio de build de una librería externa que vcpkg instala sin paquete de CMake
│  ├─ sdl-android/          el Java de SDL para Android
│  └─ vcpkg-ports/          nuestros ports de vcpkg, que parchean librerías de terceros
├─ .devcontainer/           imágenes Docker de desarrollo: Clang, libc++, CMake, vcpkg, Node y VitePress (ADR 0015);
│                           y la de Wine
├─ .github/
│  ├─ workflows/            ci.yml (comprobaciones de los pull requests), release.yml (versión de prueba en cada
│  │                        fusión), promote.yml (versión estable),
│  │                        platform-check.yml, docs-pages.yml
│  ├─ actions/              pasos compartidos de los flujos
│  ├─ CONTRIBUTING.md       enlace a apps/docs/contributing.md
│  └─ pull_request_template.md
├─ CMakeLists.txt           add_subdirectory(vendors), (packages) y (apps), y los tests del repositorio
├─ CMakePresets.json        linux-clang-*, windows-clang-*, windows-cross*, macos-*, ci y windows-ci
├─ vcpkg.json               dependencias con versiones fijadas
├─ .clang-format · .clang-tidy · .clangd · .editorconfig · .gitattributes · .gitignore · .luacheckrc · stylua.toml
└─ README.md · LICENSE
```

El paquete base extraído (`<content>/base/`) no aparece porque **nunca está en el repositorio**: se genera a partir del disco de cada usuario y
está en `.gitignore` (ver [política legal](../legal/assets.md)).

Los paquetes de `packages/` no pueden depender de nada de `apps/`, el motor solo usa el motor y `packages/game/` solo
tiene módulos de la capa de juego. CMake lo comprueba al configurar ([reglas de dependencias](dependency-rules.md#reglas-de-carpeta)).
`vendors/` queda fuera de esas reglas: no tiene módulos, solo envoltorios de build para librerías externas
que instala vcpkg sin un paquete de CMake.

## Movidos a sus propios repositorios

- [dw-mapper](https://github.com/Indie-Modding-Games/dw-mapper): el editor de mapas `dwe-mapper` y su servidor MCP, con los crates de mapas, paquetes e historia.
- [dw-launcher](https://github.com/Indie-Modding-Games/dw-launcher): el lanzador y la pasarela de la beta. Las versiones de este repositorio siguen distribuyendo el
  lanzador ([Publicar una versión](../modules/apps/launcher.md#publicar-una-versión)).
- [dw-signal](https://github.com/Indie-Modding-Games/dw-signal): el servidor de señalización del versus en línea y de las salas cooperativas.
- [dw-studio](https://github.com/Indie-Modding-Games/dw-studio): DWE Studio, archivado.

## Forma de un paquete

Todos los paquetes con código C++, del motor, del juego o de las apps, tienen la misma forma:

```
packages/engine/render/
├─ CMakeLists.txt           dwe_add_module(render LAYER systems DEPS core rhi)
├─ README.md                qué es, de qué depende y los comandos para compilarlo y probarlo solo
├─ src/                     headers públicos en la raíz (MapRenderer.hpp, RenderCamera.hpp), el resto en carpetas de subsistema
└─ tests/                   tests unitarios del módulo
```

- El nombre del paquete es el de su carpeta (`render`). CMake le da un target `pkg_render` que compila sus
  librerías, programas y tests, y una etiqueta de ctest `render` con sus tests.
- Su documentación larga es una página del sitio, `apps/docs/modules/<grupo>/<módulo>.md` (aquí
  `apps/docs/modules/engine/render.md`); el README de la carpeta es corto y enlaza a ella.
- Otro módulo solo puede incluir los headers de la raíz de `src/` (`#include <MapRenderer.hpp>`). Las carpetas de
  subsistema dentro de `src/` son privadas.
- Los namespaces siguen el módulo: `dwe::render`, `dwe::game::battle`.
- Un módulo nuevo se declara con `dwe_add_module`, que aplica los warnings, los sanitizers y el chequeo de
  dependencias; un programa, con `dwe_add_app`.
