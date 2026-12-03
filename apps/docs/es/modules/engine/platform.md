# platform

Ventana, eventos y mandos sobre SDL3 ([ADR 0003](../../adr/0003-vulkan-and-sdl3.md)). Traduce los eventos de SDL a tipos propios (`dwe::platform::Event`), así que el resto del motor no ve SDL.
`Window::setTextInput` enciende la entrada de texto de la ventana; mientras está encendida, lo que escribe el
teclado llega como `TextTyped` (UTF-8, según la distribución del teclado, no sus teclas). El juego la enciende solo
mientras una caja de nombres está abierta.

`process.hpp` ejecuta otros programas (`runProcess`: sin shell, con su salida estándar recogida y sus errores a los
del programa que lo llama) y dice dónde está el ejecutable que corre (`executableFolder`) y cómo se llama un programa
en el sistema (`executableFileName`). No necesitan una `Platform`. El juego lo usa para pedirle a `dwx` la imagen del
disco de los assets de desarrollo.

`ChildProcess` lee la salida estándar y de error de un programa juntas, línea a línea, sin esperar, y termina y espera
al programa cuando se va. La parte del sistema es un `ProcessBackend` (`src/process/`): los procesos de SDL en los
sistemas de escritorio (`process_sdl.cpp`) y `posix_spawn` con una tubería en Android (`posix/process_posix.cpp`),
donde SDL no tiene procesos; la lista de CMake del módulo compila uno de los dos. Un programa terminado por una señal
deja 128 más el número de la señal, y uno cuyo estado no se puede leer deja -1, nunca un éxito.

Android no tiene ejecutable propio: `executableFolder` es la carpeta de bibliotecas nativas (con `dladdr`), el único
sitio desde el que una app puede ejecutar un programa, así que los programas que lleva se llaman como bibliotecas
(`packagedProgramFileName`: `lib<nombre>.so`). `androidFilesFolder` (`app_folders.hpp`) es el almacenamiento interno de
la app, donde la actividad del APK copia los paquetes del equipo. `copyToFile` (`file_copy.hpp`) copia una ruta, o en
Android la dirección `content://` que da el selector de archivos, con los streams de SDL. Ese código vive en
`src/android/`, y el del escritorio en `src/desktop/`.

En Windows, cada programa del proyecto (y cada ejecutable de tests) lleva incrustado el manifiesto
`packages/tooling/cmake/windows/utf8.manifest` (`dwe_use_utf8` en `packages/tooling/cmake/DweModule.cmake`), que pide UTF-8 como página de códigos.
Así `argv`, las rutas hechas de `std::string` y las funciones de ficheros del CRT van en UTF-8 como en Linux, y una
ruta bajo `%APPDATA%` con un nombre de usuario fuera de la página ANSI funciona. **Necesita Windows 10 1903 o
posterior**; en uno anterior el manifiesto se ignora. El test «on Windows a program's char strings are UTF-8» lo
comprueba en la CI de Windows.
