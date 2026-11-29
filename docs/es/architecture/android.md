# Android

dwe también funciona en teléfonos y tabletas Android. Como en PC, el jugador instala una app, trae su propia imagen de
disco y la app la lee en el dispositivo; nada del juego original va dentro de la app. La decisión está en la
[ADR 0027](../adr/0027-android-as-a-target.md); esta página explica cómo encajan las piezas, cómo se construye la app y
qué no funciona todavía.

## Un APK: el launcher y el juego

En PC el launcher es un programa aparte que descarga el juego y lo arranca como otro programa. Android no tiene
programas sueltos que arrancar, así que el APK lleva los dos, como dos actividades de una misma app:

| Parte | Qué es en Android | De dónde sale |
|---|---|---|
| Launcher | `MainActivity`, la actividad de Tauri 2 con la UI web del launcher | `apps/launcher` (el mismo crate que en PC, compilado como `libdwe_launcher.so`) |
| Juego | `GameActivity`, una actividad de SDL3, en un proceso propio (`:game`) | `apps/game` compilado como `libmain.so` (su `main` es `SDL_main`) más `libSDL3.so` |
| Lector de discos | `libdwx.so`, el programa `dwx` con nombre de biblioteca | `apps/dwx` |
| Packs del equipo | `assets/packs/` en el APK, copiados al almacenamiento de la app cuando cambia su versión | `content/packs` cocinado en archivos `.pak`, como en un paquete de PC |

El juego corre en su propio proceso para que un cierre inesperado del juego nunca se lleve el launcher, y para que el
estado global de SDL no se cruce con el del WebView. **Jugar** en el launcher pide a `MainActivity` (por JNI, desde
Rust) que arranque `GameActivity` con la misma línea de órdenes que el launcher de PC pasa a `dwe-game` (`--content`,
`--mods`, las opciones gráficas); `GameActivity.getArguments()` se la entrega a `SDL_main`. Cuando `SDL_main` termina,
la actividad cierra su proceso, y el launcher lee `logs/game.log` y el archivo con el código de salida que deja el
juego, igual que en PC lee el código de salida.

Las partes del launcher que solo tienen sentido en PC quedan fuera de la compilación de Android: descargar y
actualizar el juego (el juego va en el APK y se actualiza con él), actualizar el propio launcher, el llavero del
sistema, las páginas de controladores y la comprobación del sistema que arranca el juego como programa aparte. El APK
se actualiza entero, fuera del launcher.

## Procesador, versión de Android y gráficos

| Elemento | Elección | Por qué |
|---|---|---|
| ABI | `arm64-v8a`; `x86_64` solo para el emulador de la CI | Todo teléfono con una GPU capaz de mover el renderizador es ARM de 64 bits |
| Android mínimo | API 29 (Android 10) | `posix_spawn` y `aligned_alloc` en bionic (API 28), la regla de que solo la carpeta de bibliotecas de la app puede tener programas (W^X, desde la API 29) es la única que hay que seguir, y el cargador de Vulkan admite 1.1 en adelante |
| Objetivo | API 36 | Lo que piden las tiendas para apps nuevas |
| Tamaño de página | Bibliotecas alineadas a 16 KB | El NDK r28 y posteriores alinean por defecto; los dispositivos con Android 15 y páginas de 16 KB lo necesitan |
| Vulkan | 1.3, o 1.2 con `VK_KHR_dynamic_rendering` y `VK_KHR_synchronization2` (el camino compatible) | El renderizador necesita descriptores bindless y direcciones de búfer ([ADR 0019](../adr/0019-bindless-descriptors.md)), que tienen los controladores de Adreno 6xx en adelante, Mali-G7x en adelante y Xclipse. El camino 1.4 queda para los controladores de escritorio: el juego lo prueba primero, como en PC, y la mayoría de teléfonos responde con 1.3 |

El juego comprueba la GPU al arrancar exactamente igual que en PC ([diagnóstico gráfico](graphics-diagnosis.md)): un
teléfono sin las funciones de arriba recibe el mismo mensaje, no un cierre. El modo software con lavapipe es de
escritorio y no va en el APK. El perfil de Vulkan de Android de 2022 (`VP_ANDROID_baseline_2022`) no garantiza las
direcciones de búfer ni la indexación de descriptores, así que la ficha de la tienda nombra las GPU en lugar de una
versión de Android.

## Toolchain: NDK r30 y C++26

El motor está escrito en C++26 contra Clang y libc++ 22 ([ADR 0002](../adr/0002-cpp26.md)). El NDK trae su propio
Clang y su libc++, compilados de la misma revisión de LLVM, así que la compilación de Android los usa, con
`c++_static` (libc++ enlazada dentro de cada `.so`, como libc++ se enlaza estática en Linux y macOS):

- **NDK r30** (`30.0.16248370`, LLVM `clang-r574158c`, la rama de desarrollo de LLVM 22). Conoce todas las funciones
  del lenguaje que usa el motor, y su libc++ tiene las partes de la biblioteca en las que el motor se apoya:
  `std::print`, `std::format`, `std::expected`, `std::ranges::to` y `contains`, `std::jthread` y `std::stop_token`
  (estables desde libc++ 20, sin `-fexperimental-library`) y `std::from_chars` de coma flotante. La primera
  compilación en la CI es la prueba real; lo que encuentre se apunta en [Qué no funciona todavía](#que-no-funciona-todavia).
- Las dependencias vienen de vcpkg con dos triplets propios, `arm64-android-libcxx` y `x64-android-libcxx`
  (`tooling/triplets/`), que encadenan el toolchain de Android de vcpkg (el `android.toolchain.cmake` del NDK) con
  `ANDROID_PLATFORM=29` y `ANDROID_STL=c++_static`. SDL3 es la única biblioteca compartida: la actividad Java de SDL la
  carga por nombre.
- En Android el cargador de Vulkan es el `libvulkan.so` del sistema, así que `vulkan-loader` y las capas de validación
  no se instalan para Android (filtros de plataforma en `vcpkg.json`).

Cuando el NDK va por detrás de lo que usa el motor, en este orden:

1. **Un shim pequeño en `core`**, como el que el motor ya tiene para `std::from_chars` de coma flotante con la libc++
   antigua de Apple (`core/number_text.hpp`): una función propia con el mismo nombre, elegida al compilar.
2. **Un NDK más nuevo** (sus versiones canary siguen la rama principal de LLVM).
3. **Nuestro propio Clang y libc++**: la versión de LLVM compilada para `aarch64-linux-android29` contra el sysroot
   del NDK, con libc++ y libc++abi del build de runtimes de LLVM, como hace `scripts/package/macos_cross_libs.sh`
   para los Mac Intel. Cuesta un trabajo de CI con caché y libera al motor del calendario del NDK.

## El disco del jugador

1. **Importar.** *Instalar desde el disco* en el launcher abre el selector de archivos de Android (Storage Access
   Framework, `ACTION_OPEN_DOCUMENT` con varios archivos permitidos, para que una hoja CUE y sus BIN vengan juntos).
   Android da a la app un flujo de datos, no una ruta, y una hoja CUE nombra sus BIN por ruta, así que el launcher
   copia los archivos elegidos a `files/disc/` en el almacenamiento de la app, tras comprobar el espacio libre (la
   imagen más el contenido extraído, unos 1,5 GB).
2. **Extraer.** El launcher ejecuta `libdwx.so identify`, `extract --progress` y `cook-pak` sobre la copia,
   exactamente como en PC. Android solo deja que una app arranque programas desde su propia carpeta de bibliotecas,
   así que `dwx` va empaquetado como biblioteca (`libdwx.so`) y el APK mantiene sus bibliotecas extraídas
   (`useLegacyPackaging`), lo que lo deja en `nativeLibraryDir` como un archivo ejecutable.
3. **Limpiar.** Tras una instalación correcta se borra la copia del disco salvo que el jugador pida conservarla; el
   registro de instalación la sigue nombrando, y volver a leer el disco (una versión nueva del extractor) la pide con
   el selector.

## Almacenamiento

Todo vive en el almacenamiento interno de la app (`Context.getFilesDir()`, privado y borrado con ella):

| Ruta | Qué |
|---|---|
| `files/settings.json` | Los ajustes del launcher |
| `files/dwe/content/` | El contenido instalado (`base.pak` y el registro de instalación) |
| `files/dwe/logs/` | Los registros del launcher y del juego |
| `files/packs/` | Los packs del equipo copiados de los assets del APK |
| `files/bin/` | Vacía: la carpeta del ejecutable del juego, para que encuentre los packs a su lado como en un paquete de PC |
| `files/disc/` | La copia del disco mientras se lee |
| La ruta de preferencias de SDL | Las partidas y los ajustes del juego |

`MainActivity` pasa estas carpetas a Rust por el entorno (`DWE_ANDROID_FILES`, `DWE_ANDROID_LIBS`) antes de que
arranque el launcher, así que ningún código de Rust necesita JNI para encontrarlas.

## Controles

Los mandos (Bluetooth o USB) ya funcionan: SDL3 los lee en Android como en PC y la capa de entrada los traduce a
acciones ([ADR 0014](../adr/0014-gamepads-and-input.md), [controles](controls.md)). El táctil tiene un **mando en
pantalla**: un dispositivo de la capa de entrada como el teclado o un mando, dibujado por la UI sobre el juego, que
convierte los toques de SDL en las mismas acciones (stick, los cuatro botones frontales, gatillos, Start y Select).
Los iconos de botones lo muestran como el dispositivo en uso; se oculta mientras se usa un mando y vuelve con el
siguiente toque. El botón Atrás de Android es la acción de cancelar. Un teclado y un ratón conectados a una tableta
funcionan como en PC.

## Compilación

`.github/workflows/android.yml` genera el APK en los runners de GitHub; los contenedores del proyecto no tienen el SDK
de Android. Se ejecuta con cada push a `feat/android` y a mano (`workflow_dispatch`):

1. **game-libs** (un trabajo por ABI): el NDK r30 y el triplet de Android de vcpkg compilan `libmain.so`,
   `libSDL3.so` y `libdwx.so` (presets `android-arm64-release` y `android-x64-release`). La caché binaria de vcpkg y
   ccache se guardan entre ejecuciones.
2. **apk**: JDK 17, el SDK de Android, los targets de Rust para Android y la CLI de Tauri compilan el launcher
   (`tauri android build --debug`) con las bibliotecas del juego y la actividad Java de SDL en el mismo proyecto de
   Gradle, firmado con la clave de depuración. El APK se sube como el artefacto `dwe-android-debug`.
3. **smoke**: un emulador `x86_64` (SwiftShader para Vulkan) instala el APK, abre el launcher, arranca el juego y sube
   las capturas como `dwe-android-screens`. Sin disco, el juego se queda en la pantalla del primer arranque que lo
   pide, que es hasta donde puede llegar la CI.

## Qué no funciona todavía

- El cooperativo en línea, el versus y los add-ons que usan la red se compilan, pero no se han probado en un teléfono.
- Las herramientas de desarrollo (el socket de control, los reportes con F12, el menú de desarrollo) necesitan un
  teclado.
- La carpeta de mods y las imágenes propias del jugador necesitan su propio selector de archivos; de momento quedan
  fuera.
- Una compilación de release firmada con la clave del proyecto, y su publicación, son un paso posterior.
