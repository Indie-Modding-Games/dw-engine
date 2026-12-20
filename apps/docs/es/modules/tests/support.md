# Soporte de tests

Lo que comparten los tests de todos los módulos, enlazado con `dwe_test_main`.

`<TestSupportUserAssets.hpp>` es el único sitio que lee las variables con los assets propios del usuario que
`packages/tooling/dev.sh` monta en solo lectura: `userDisc()` (`DWE_DISC`, la imagen del disco), `userContent()`
(`DWE_CONTENT`, una carpeta extraída con `dwx`) y `userDecomp()` (`DWE_DECOMP`, una copia del decomp). La CI no tiene
ninguno: un test que los necesita se salta cuando no están y su nombre empieza por «the user's disc» para correr como
test lento.

`<TempFolder.hpp>` es `TempFolder`, una carpeta con nombre único bajo la carpeta temporal del
sistema que se borra con todo lo que tiene al final del test. El juego y las herramientas no leen estas variables: en desarrollo usan `--dev-assets`
([assets de desarrollo](../../architecture/development-assets.md)).

`<TestSupportZipWriter.hpp>` escribe archivos `.zip` en los tests (`zipArchive`, `writeZip`, `zipFilesOf` para
una carpeta entera), con cabeceras que se pueden falsear (método, tamaño declarado, cifrado, atributos de enlace) para
probar los rechazos del lector de `content`.

`<TestSupportScriptWarpFixtures.hpp>` es el `field/script_warps` de un script sintético con una recursión: los
tests de `formats` comprueban que la extracción lo da y los de `field`, que el campo toma ese warp y lo registra una
vez.

`SignalReplay.hpp` (target `dwe_signal_replay`) reproduce ante el cliente del juego una transcripción del servidor de
señalización. `test/lobby.test.ts` de [dw-signal](https://github.com/Indie-Modding-Games/dw-signal) graba la transcripción
(`packages/testing/support/signal/lobby-transcript.json`: un lobby co-op de cuatro, la apertura, los mensajes y el cierre
de cada socket, con el código y el token de la sala como marcadores) desde el código real del servidor y falla cuando el
servidor ya no dice eso; `DWE_UPDATE_TRANSCRIPT=1` la vuelve a escribir tras un cambio de protocolo a propósito. El lado
del juego la reproduce: cada socket que abre el cliente toma el siguiente de la transcripción, y tiene que abrir su URL y
decir lo que dijo el cliente de la transcripción (`packages/engine/net/tests/SignalLobbyContractTests.cpp` para el
cliente de señalización, la lista pública, `/v1/info` y los avisos de la sala; `apps/game/tests/OnlineLobbyContractTests.cpp`
para la lista de salas tal como la muestran las pantallas). ctest corre también el lado de Node cuando hay Node 22.18 o
posterior.

`StandInBasePacks.hpp` y `ExtractedContentPacks.hpp` (target `dwe_test_packs`) montan packs para un test.
`StandInBasePacks` pone una carpeta de pack (el pack del juego, `DWE_GAME_PACK`) sobre un pack base con las tablas del
original vacías, así las reglas y los datos del pack del juego cargan sin disco; `ExtractedContentPacks::open()` monta el
contenido que nombra `DWE_CONTENT`, o no da nada y omite el caso cuando no está. Los dos montan con `TestPackMount.hpp`.
