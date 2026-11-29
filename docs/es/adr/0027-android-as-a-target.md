# 0027. Android como segundo objetivo, con un APK para el launcher y el juego

- **Estado:** Propuesta
- **Fecha:** 2026-11-29
- **Modifica:** la [ADR 0013](0013-native-pc-game.md), que dejaba fuera los móviles

## Contexto

La [ADR 0013](0013-native-pc-game.md) hizo del juego un juego nativo de PC y dejó fuera los móviles. Los jugadores
pidieron jugar en el teléfono, y casi todo el motor ya encaja: SDL3 funciona en Android, el renderizador es Vulkan, la
entrada va por acciones ([ADR 0014](0014-gamepads-and-input.md)) y el launcher es Tauri 2, que genera apps de Android.
Lo que no encaja es la forma de la versión de PC: un launcher que descarga el juego y lo arranca como otro programa, y
un jugador que le indica una imagen de disco de su disco duro.

## Decisión

Android es un segundo objetivo, detrás del PC. Lo que se entrega es **un APK** con el launcher de Tauri como actividad
principal y el juego como actividad de SDL3 en un proceso propio, más `dwx` como programa dentro de la carpeta de
bibliotecas del APK. El jugador elige su imagen de disco con el selector de archivos de Android, la app la copia a su
almacenamiento privado y la lee allí con `dwx`, como en PC. El juego se compila con el Clang y la libc++ del NDK (r30,
LLVM 22) para `arm64-v8a`, Android 10 (API 29) en adelante, Vulkan 1.3 o el camino compatible 1.2. El táctil tiene
un mando en pantalla como un dispositivo más de la capa de entrada; los mandos funcionan a través de SDL. La
experiencia de PC de la ADR 0013 no cambia: el PC sigue siendo el objetivo principal y no se le recorta nada por el
teléfono. Los detalles están en [Android](../architecture/android.md).

## Consecuencias

- El juego y el launcher mantienen un solo código; lo propio de Android es una capa de plataforma
  (`#ifdef __ANDROID__` en `platform`, `cfg(target_os = "android")` en el launcher) y un proyecto de Gradle, no un
  fork.
- El APK lleva el juego dentro, así que la descarga y la actualización del juego desde el launcher, y las del propio
  launcher, son solo de PC; una versión de Android se publica como un APK nuevo.
- La CI gana un flujo de Android en los runners de GitHub (`android.yml`) con el NDK, el SDK y un emulador; los
  contenedores del proyecto siguen sin ellos.
- Toda función nueva para el jugador tiene que funcionar con el táctil, o decir que necesita un mando o un teclado.
- Cuando la libc++ del NDK va por detrás del C++26 que usa el motor, el hueco se cierra con un shim en `core`, un NDK
  más nuevo o nuestra propia compilación de LLVM para Android, en ese orden.

## Alternativas descartadas

- **El juego como un segundo APK que instala el launcher:** dos instalaciones para el jugador, y Android pide permiso
  para instalar apps de origen desconocido.
- **Solo el juego, sin el launcher:** habría que reescribir en la UI del juego la importación del disco, los ajustes y
  el gestor de add-ons.
- **Un launcher solo para Android en Kotlin:** un segundo launcher que mantener al día con el de PC.
- **OpenGL ES para teléfonos antiguos:** un segundo renderizador; los teléfonos sin Vulkan 1.2 son cada vez menos.
