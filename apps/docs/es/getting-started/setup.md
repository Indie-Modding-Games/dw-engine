# Preparar el entorno

Si buscas el recorrido completo desde la compilación hasta el arranque con tu disco, consulta [Ejecutar el juego](play.md).

Todo se compila dentro de un contenedor Docker ([ADR 0015](../adr/0015-container-development.md)). En tu máquina
solo necesitas Docker, git y el driver de tu GPU con soporte de Vulkan 1.3.

## 1. Instalar Docker (Ubuntu)

```bash
sudo apt update && sudo apt install -y docker.io docker-buildx
sudo usermod -aG docker $USER
```

Cierra sesión y vuelve a entrar para que el grupo `docker` se aplique. Comprueba que funciona:

```bash
docker run --rm hello-world
```

> Estar en el grupo `docker` equivale a tener permisos de root en la máquina. Es lo habitual en una máquina de
> desarrollo.

## 2. Compilar

```bash
packages/tooling/dev.sh image       # crea la imagen de desarrollo (una vez, o cuando cambie el Dockerfile)
packages/tooling/dev.sh configure   # la primera vez vcpkg compila las dependencias: tarda un rato
packages/tooling/dev.sh build
packages/tooling/dev.sh test
```

El preset por defecto es `linux-clang-debug`, con ASan y UBSan. Para otro: `PRESET=linux-clang-release
packages/tooling/dev.sh configure`.

Los objetos compilados se guardan en una caché de ccache (el volumen `dwe-ccache`), así que volver a compilar algo
que ya se compiló, aunque sea en otra carpeta o worktree del repositorio, sale de la caché. El build, los tests,
clang-tidy y clang-format usan todos los núcleos; `DWE_JOBS=6` los limita.

### Velocidad de compilación

Dos opciones de CMake (packages/tooling/cmake/DweBuildSpeed.cmake) aceleran un build limpio sin cambiar lo
que hace el código:

- `DWE_PCH` (activa por defecto): cada target precompila las cabeceras estándar que incluye la mayoría de
  las fuentes (`DwePrecompiled.hpp`), y doctest en los programas de pruebas. Una fuente con opciones de
  compilación propias (un nivel de optimización, por ejemplo) lee sus cabeceras ella misma. Las fuentes
  siguen incluyendo lo que usan: un build con `-DDWE_PCH=OFF` lo comprueba. Con ccache como lanzador del
  compilador, el build fija lo que ccache necesita para guardar las fuentes que cargan una cabecera precompilada;
  ccache no puede guardar las de clang-cl, así que un build de clang-cl con caché la apaga.
- `DWE_UNITY` (activa en los builds de paquete, apagada en el resto): cada target compila sus fuentes en
  lotes de `DWE_UNITY_BATCH_SIZE` (16), una unidad de traducción por lote. Cambiar una fuente recompila todo
  su lote y `compile_commands.json` nombra los lotes, cuando clang-tidy y clangd necesitan cada fuente, así
  que el día a día la deja apagada. Se activa con `-DDWE_UNITY=ON`.

Las fuentes de un target pueden acabar en una sola unidad de traducción, así que en código nuevo:

- Dos fuentes de un target no pueden definir el mismo nombre con enlace interno (un namespace anónimo o
  `static`): las constantes, funciones y tipos de prueba locales llevan un nombre propio del archivo
  (`ShopCountKey`, no `CountKey`), o el valor que comparten varios archivos va a una cabecera del paquete.
- Nada de `using namespace` a nivel de namespace en una fuente: llega a las fuentes que vienen después en el
  lote. Ponlo dentro de una función o califica los nombres.
- Sobrecargas de una función local en dos fuentes son una trampa: en un lote, una llamada puede tomar sin
  aviso la del otro archivo. Usa nombres distintos.
- Una fuente que define la macro de implementación de una librería de una sola cabecera, o que incluye
  windows.h, queda fuera de los lotes con `dwe_unity_exclude("motivo" archivo.cpp)` en su CMakeLists.txt.

Un build unity de todo el árbol encuentra las colisiones: `cmake build/ci -DDWE_UNITY=ON
-DDWE_UNITY_BATCH_SIZE=0` pone cada target en una sola unidad de traducción.

### Compilar y probar un paquete

Cada carpeta de `packages/` y de `apps/` es un paquete, con el nombre de su carpeta (`packages/engine/core` es `core`,
`apps/game` es `game`; `repo` son los tests del propio repositorio). No hace falta compilar todo para trabajar en uno:

```bash
packages/tooling/dev.sh packages                          # los paquetes: nombre, carpeta, tipo y de qué dependen
packages/tooling/dev.sh build --filter core               # solo core (el target pkg_core)
packages/tooling/dev.sh test --filter core                # sus tests (la etiqueta de ctest core)
packages/tooling/dev.sh test --filter 'game...'           # game y todo lo que usa
packages/tooling/dev.sh test --filter '...core'           # core y todo lo que lo usa
packages/tooling/dev.sh test --filter 'packages/game/*'   # los paquetes de una carpeta
packages/tooling/dev.sh affected                          # lo que cambió desde origin/main y lo que depende de ello
packages/tooling/dev.sh test --affected                   # solo los tests de eso
```

`--filter` se puede repetir y se junta con `--affected`. `affected` compara con la base de la rama y el árbol de
trabajo; otra base con `DWE_AFFECTED_BASE=<rama o commit>`. Las dependencias salen de los `CMakeLists.txt`
(`packages/tooling/packages.py`). El lanzador se compila y se prueba con `packages/tooling/launcher.sh` y la pasarela de la beta con
`node --test`; los demás paquetes, con su target `pkg_<nombre>` de CMake.

### Comprobar antes de un PR

```bash
packages/tooling/dev.sh check-commit   # lo de cada commit: build con warnings como errores y los tests rápidos
packages/tooling/dev.sh check-full     # más que la CI de un pull request: además formato y lint de todo, el sitio de
                              # documentación, tests lentos y clang-tidy
```

Las dos usan el preset `ci`, guardan el log de cada paso en `build/logs/` (o en `DWE_LOG_DIR`) y terminan con error
si falla algo. Los tests lentos son los que leen el disco del usuario o el contenido extraído de él (la etiqueta
`slow` de ctest): sin `DWE_DISC` ni `DWE_CONTENT` pasan al momento. Detalle en el
[ADR 0015](../adr/0015-container-development.md).

### Con tu disco

El contenedor no ve nada fuera del repositorio. Para que las herramientas y los tests del disco lean tu copia, pon en
`DWE_DISC` la ruta de la imagen (`.bin` o `.cue`):

```bash
DWE_DISC="$HOME/juegos/Mi disco (USA).bin" packages/tooling/dev.sh test
```

`dev.sh` monta la carpeta de la imagen **solo lectura** en la misma ruta dentro del contenedor y le pasa `DWE_DISC`.
Pon la ruta entre comillas si tiene espacios o paréntesis. Sin `DWE_DISC`, los tests que necesitan el disco se saltan
(la CI nunca lo tiene). Igual con `DWE_CONTENT` (una carpeta extraída con `dwx`) y `DWE_DECOMP` (una copia del
decomp, para los tests que comparan con él); los tests los leen solo a través de `packages/testing/support`
([página del módulo](../modules/tests/support.md)). Para jugar con tus assets locales sin empaquetar nada, mira
[assets de desarrollo](../architecture/development-assets.md).

## 3. Jugar

```bash
packages/tooling/dev.sh run
```

El juego se ejecuta en tu máquina, no en el contenedor. En debug activa las validation layers de Vulkan; si no están
instaladas (un build sin la feature `validation`), avisa en el registro (`validation layer unavailable`) y sigue sin ellas.

- Muévete con WASD, las flechas, la cruceta o el stick izquierdo de cualquier mando.
- `º`/`` ` `` o `F1` abre la consola de desarrollo. Ahí puedes escribir Lua: `marker.x = 100`.
- Edita `apps/game/scripts/main.lua` con el juego abierto: se recarga al guardar.
- En la ventana Frame del overlay, **asset viewer** abre el [visor de assets](../guides/asset-viewer.md). Monta
  `content/base`, o la carpeta que pases con `packages/tooling/dev.sh run --content <carpeta>`.
- `packages/tooling/dev.sh run --content <contenido extraído> --model-viewer` muestra, en vez de la escena de prueba, el
  jugador y el compañero con cada una de sus animaciones ([modelos](../architecture/models.md#visor-de-modelos)).
- Si tu mando no se reconoce, deja un `gamecontrollerdb.txt` de SDL en la carpeta desde la que lanzas el juego.
- `packages/tooling/dev.sh run --check-content content/base` no abre ventana: monta los paquetes de la carpeta (carpetas y
  archivos `.pak`), abre cada asset con los lectores del motor (PNG, KTX2, glTF, YAML, Ogg Opus, WAV, SF2, MIDI,
  Y4M), lista los que fallan y termina con error si hay alguno. Con `--mods <carpeta>` (se puede repetir) monta
  encima los mods de esas carpetas, como el juego, y abre también los suyos.
- `packages/tooling/dev.sh run --content <contenido extraído> --list-saves` no abre ventana: escribe en el log cada ranura de
  guardado (vacía, su cabecera o por qué no se lee). `--saves <carpeta>` usa otra carpeta de partidas en vez de la
  de los datos del usuario ([partidas guardadas](../architecture/save.md#dónde-están-los-ficheros)).

## Windows

> `.github/workflows/platform-check.yml` sigue estos pasos, con el preset `windows-ci`, en un Windows de GitHub (cada
> lunes y a mano). La comprobación `windows` de cada pull request solo compila de forma cruzada desde Linux
> ([el build de Windows desde Linux](#el-build-de-windows-desde-linux)).

En Windows no se usa el contenedor: se compila con **clang-cl** y la biblioteca estándar de MSVC.

1. Instala Visual Studio 2022 (o sus Build Tools) con "Desarrollo para el escritorio con C++", y LLVM 20 o posterior
   (`clang-cl` en el `PATH`).
2. Clona vcpkg en el commit del `builtin-baseline` de `vcpkg.json`, ejecuta `bootstrap-vcpkg.bat` y define
   `VCPKG_ROOT` apuntando a esa carpeta.
3. Desde una "Developer PowerShell for VS 2022" (trae CMake y Ninja):

```powershell
cmake --preset windows-clang-debug
cmake --build --preset windows-clang-debug
ctest --preset windows-clang-debug
```

Las dependencias se compilan con el triplet `x64-windows-static` (librerías estáticas y CRT estático, `/MT`), así
que el juego no necesita que el jugador instale el runtime de Visual C++. El cargador de Vulkan (`vulkan-1.dll`) se
copia junto al ejecutable. Para activar las validation layers en debug:
`$env:VK_LAYER_PATH = "build\windows-clang-debug\vcpkg_installed\x64-windows-static\bin"`. Los builds de Windows
no llevan sanitizers.

### El build de Windows desde Linux

El preset `windows-cross` compila y enlaza desde el contenedor lo mismo que `windows-ci` (clang-cl, debug, CRT
estático, warnings como errores), así que los errores de la biblioteca estándar de MSVC salen en local y no solo en la
CI. Usa el `clang-cl` y el `lld-link` de la imagen contra el CRT, la STL de MSVC y el Windows SDK que descarga
[xwin](https://github.com/Jake-Shadle/xwin):

```bash
packages/tooling/dev.sh windows-sdk                       # una vez: descarga las librerías al volumen dwe-xwin
PRESET=windows-cross packages/tooling/dev.sh configure
PRESET=windows-cross packages/tooling/dev.sh build
```

- **Licencia:** las cabeceras y librerías de Microsoft van con la licencia de Visual Studio y del Windows SDK.
  `windows-sdk` la muestra y pide aceptarla a quien lo ejecuta; `--accept-license` la da por aceptada, solo si ya la
  has leído. Esos ficheros viven en el volumen `dwe-xwin` (o en `DWE_XWIN_DIR`) y **nunca** se suben al repositorio.
- Las dependencias se compilan con el triplet `x64-windows-static-cross`: el `x64-windows-static` de siempre, pero con
  clang-cl en lugar del `cl` de Visual Studio.
- Los tests no se ejecutan: son ejecutables de Windows.
- xwin trae las librerías de Visual Studio 2022 (MSVC 14.44); la CI de Windows usa las de Visual Studio 2026 (14.51).
  Los errores de portabilidad salen igual, pero un aviso nuevo de 14.51 solo saldría en la CI.
- La primera vez vcpkg compila las dependencias para Windows (unos 4 minutos); después el build en frío tarda minuto
  y medio y, con la caché de ccache llena, segundos.

## Otros comandos

| Comando | Qué hace |
|---|---|
| `packages/tooling/dev.sh shell` | Abre una terminal dentro del contenedor |
| `packages/tooling/dev.sh format` | Formatea el C++ (clang-format), el Lua (StyLua) y el shell (shfmt), y ajusta sus comentarios a 100 columnas (`--check` solo comprueba) |
| `packages/tooling/dev.sh lint` | Pasa luacheck al Lua y shellcheck al shell |
| `packages/tooling/dev.sh setup-hooks` | Instala los hooks de pre-commit y commit-msg: comprueban la política de publicación y formatean y revisan lo que vas a commitear |
| `packages/tooling/dev.sh tidy` | Pasa clang-tidy en paralelo (necesita un `configure` previo) |
| `packages/tooling/dev.sh docs` | Construye el sitio de documentación de `apps/docs/` en `build/docs-site`; un enlace roto lo hace fallar |
| `packages/tooling/dev.sh docs-dev` | Sirve el sitio en `http://localhost:5173` (o en el puerto `DWE_DOCS_PORT`) y lo recarga al editar |
| `packages/tooling/dev.sh training-check --content <carpeta>` | Juega una sesión de cada curso del gimnasio sobre el contenido extraído y la compara con los límites del original ([comprobar el entrenamiento](../guides/check-training.md)) |
| `packages/tooling/dev.sh packages` · `affected` | Lista los paquetes y lo que afecta un cambio ([compilar y probar un paquete](#compilar-y-probar-un-paquete)) |
| `packages/tooling/dev.sh test -LE slow` | Pasa los tests sin los lentos, los que leen el disco o el contenido extraído |
| `build/<preset>/apps/dwx/dwx verify <fichero>` | Calcula el SHA-1 de una imagen o un ejecutable y dice de qué versión es |
| `build/<preset>/apps/dwx/dwx extract --list <imagen.cue>` | Lista los ficheros del disco con su SHA-1 y comprueba la tabla de ficheros del ejecutable ([Disco](../formats/disc.md)) |
| `build/<preset>/apps/dwx/dwx extract --cache <carpeta> <imagen.cue>` | Escribe la carpeta del contenido extraído del disco en una caché (la extrae la primera vez): lo que usa `--dev-assets` con `disc_image` ([assets de desarrollo](../architecture/development-assets.md#leer-el-disco-en-el-juego)) |
| `build/<preset>/apps/dwx/dwx validate --engine content/base` | Comprueba un paquete o una carpeta de paquetes: esquemas, referencias, contratos de los modelos y que cada asset se abre. Sin `--engine` los comprueba como mods ([detalle](../architecture/assets-pipeline.md#dwx-validate)) |

## Editor

El estilo es el mismo en todo el repositorio: 2 espacios, nunca tabuladores, 100 columnas. Lo fijan
`.editorconfig`, `.clang-format`, `stylua.toml`, `.luacheckrc` y `.shellcheckrc`, y el editor formatea al guardar.

- **VS Code, en el contenedor (lo recomendado).** Abre la carpeta y elige "Reopen in Container". El contenedor usa
  la imagen de desarrollo, con las versiones fijadas de clang-format, clangd, StyLua, shfmt, luacheck y shellcheck,
  así que lo que formatea al guardar es exactamente lo que comprueban la CI y el gate. Instala solas las extensiones.
- **VS Code, fuera del contenedor.** Al abrir la carpeta, acepta las extensiones recomendadas
  (`.vscode/extensions.json`): clangd, StyLua, shell-format, ShellCheck, luacheck y EditorConfig. Las de clangd,
  StyLua, shell-format y ShellCheck descargan su propio programa; StyLua descarga la versión fijada. La de luacheck
  necesita `luacheck` en el `PATH`.
- **CLion, Neovim y otros.** clangd lee `.clangd`, `.clang-format` y `.clang-tidy`; para Lua y shell, configura
  StyLua y shfmt sin opciones: StyLua lee `stylua.toml` y shfmt lee `.editorconfig`.

clangd necesita los comandos de compilación de un preset configurado (`packages/tooling/dev.sh configure`).

**Versiones.** Fuera del contenedor, un clang-format o un shfmt de otra versión puede formatear algo distinto. No
pasa nada: el hook de pre-commit y el gate usan las versiones de la imagen y lo corrigen o lo señalan.

**Hook de pre-commit.** `packages/tooling/dev.sh setup-hooks` hace que git use `packages/tooling/hooks/` en este clon (y en sus
worktrees). Antes de cada commit, el hook comprueba la política de publicación (abajo) y después formatea los
ficheros de C++, Lua y shell que están en el commit, los vuelve a añadir y les pasa luacheck y shellcheck. Si queda
un error de lint, el commit se para y dice por qué. Un fichero con cambios sin añadir, o borrado en el árbol de
trabajo, no se toca: el hook lo nombra y el gate lo comprueba. Sin Docker, sin la imagen o con una imagen sin los
formateadores (el aviso nombra los que faltan y sugiere `DWE_IMAGE=dwe-dev-speed`), avisa en una línea y deja pasar
el commit, porque el gate comprueba lo mismo. clang-tidy no corre en el hook, solo en `check-full` y el gate. Para saltarte los
hooks en un commit, `DWE_SKIP_HOOK=1 git commit ...`: avisa en una línea y deja pasar el commit sin comprobar la
política ni formatear.

**Política de publicación.** Los hooks comprueban, sin Docker y antes de formatear, la
[política legal](../legal/assets.md) y las [convenciones de commits](../conventions/commits.md). Las reglas y la
lista de palabras están en `packages/tooling/hooks/policy.sh`:

- **Palabras prohibidas en los ficheros** (pre-commit, solo avisa): el hook nombra con un `WARNING` cada
  `fichero:línea: palabra` de las líneas añadidas o cambiadas que nombran la franquicia, una consola o una empresa,
  y deja pasar el commit, porque el código interno y la API de contenido conservan los nombres originales (decisión
  del 2026-10-22). Cuenta la palabra suelta, sin distinguir mayúsculas; dentro de un identificador más largo
  (letras, cifras o `_` alrededor) no cuenta. Las líneas que el commit no toca no se miran.
- **Lista de excepciones** (`allow` en `policy.sh`): quita ruido de los avisos. Cada entrada permite un texto en
  unos ficheros y dice por qué. Hoy: la propia lista y su test; la lista de palabras de la API de historia y sus
  tests; el fichero del decomp que se cita por su nombre; una referencia de hardware y un fichero del disco; las
  familias de mandos; y el fabricante de las herramientas de Windows. Una entrada nueva se justifica en la revisión.
- **Rutas prohibidas** (pre-commit, para el commit): imágenes de disco y ficheros del juego (`*.iso`, `*.bin`,
  `*.cue`, `*.img`, `*.chd`, texturas, modelos, sonido y vídeo del disco, el ejecutable), `content/base/` y
  `content/cooked/` aunque se añadan con `-f`, partidas guardadas del emulador y tarjetas de memoria (`*.sav`,
  `*.mcd`…), trazas (`*.jsonl`), carpetas `_work/` y todo lo de `.claude/`.
- **Autor** (pre-commit, para el commit): `git var GIT_AUTHOR_IDENT` tiene que ser `Rivarux
  <2211799+Rivarux@users.noreply.github.com>`.
- **Mensaje** (commit-msg, para el commit; es texto público): no lleva `Co-Authored-By`, ni una línea «Generated with», ni menciona asistentes de IA, ni
  usa las palabras prohibidas. Las líneas de comentario de la plantilla no cuentan.

`packages/tooling/style/tests/test_policy_hooks.sh` prueba cada regla en un repositorio temporal.

Con `git commit <rutas>`, git confirma esas rutas desde un índice temporal: el commit sale formateado, pero tu índice
se queda con la versión sin formatear. Mejor `git add <rutas>` y después `git commit` sin rutas; si ya lo hiciste,
vuelve a añadir esas rutas con `git add <rutas>`.
