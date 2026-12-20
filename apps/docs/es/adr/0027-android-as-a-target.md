# 0027. El launcher en Android, leyendo el disco en el dispositivo

- **Estado:** Propuesta
- **Fecha:** 2026-11-29
- **Modifica:** la [ADR 0013](0013-native-pc-game.md), que dejaba fuera los móviles

## Contexto

La [ADR 0013](0013-native-pc-game.md) hizo del juego un juego nativo de PC y dejó fuera los móviles. Los jugadores
pidieron jugar en el teléfono. El launcher es Tauri 2, que genera apps de Android, y `dwx` es C++26 portable sin
ventana ni GPU. Ejecutar el propio juego en Android es otro trabajo, de otro desarrollador; necesita el contenido
extraído del jugador en el dispositivo y un launcher desde el que arrancarlo.

## Decisión

El launcher se compila como APK de Android con las mismas pantallas que en PC. Lee el disco del jugador en el
dispositivo: la imagen se elige con el selector de archivos de Android, se copia al almacenamiento de la app y la lee
`dwx`, compilado con el NDK (r30, LLVM 22) y empaquetado en el APK como `libdwx.so`, que el launcher ejecuta como en
PC. El contenido extraído queda en el almacenamiento privado de la app, en una ruta fija. Lo que solo tiene sentido en
PC (descargar el juego, actualizar el launcher, la comprobación de la GPU) se oculta en Android. El juego se conecta
después como una actividad de la misma app que responde a un intent `PLAY`; hasta que exista, *Jugar* dice que el
juego aún no está disponible en este dispositivo. Los detalles y el contrato de traspaso están en
[Launcher de Android](../architecture/android.md).

## Consecuencias

- Un solo código: lo propio de Android en el launcher son ramas `cfg(target_os = "android")` y un proyecto de
  Gradle, y `dwx` gana una opción de compilación que solo lo compila a él (`DWE_DWX_ONLY`).
- La CI gana un flujo de Android en los runners de GitHub (`android.yml`, que luego pasó a
  [dw-android](https://github.com/Indie-Modding-Games/dw-android)); los contenedores del proyecto siguen sin el SDK.
- Los jugadores pueden preparar su contenido en el teléfono antes de que el juego funcione allí.
- Toda función nueva del launcher tiene que funcionar en Android o quedar oculta allí.

## Alternativas descartadas

- **Extraer en un PC y copiar el contenido al teléfono:** dos dispositivos y un paso manual para el jugador.
- **El juego como un segundo APK:** no podría leer el almacenamiento privado del launcher sin un `FileProvider`, y el
  jugador instalaría dos apps.
- **Un launcher solo para Android en Kotlin:** un segundo launcher que mantener al día con el de PC.
