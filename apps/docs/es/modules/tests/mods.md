# Mods de ejemplo de los tests

Paquetes **sintéticos** que usan los tests y las rutas de autotest para comprobar que un mod añade y sustituye
contenido por ID sin código propio ([tablas por entradas](../../architecture/vfs.md#tablas-por-entradas)). No
llevan nada del juego original: todos los valores, la imagen y el modelo están inventados.

## `example_mod`

Un mod de la capa `mods` que depende de `base` y del paquete `game` y declara `api: "1.4"`, obligatoria en un mod. Muestra las tres cosas que puede hacer un mod:

| Qué | Ficheros |
|---|---|
| **Añade un Digimon** `example_mod:pebblemon` | Su fila en `data/digimon.yaml` (sin `index`: lo pone el motor) y en `data/raise.yaml`, su modelo en `digimon/example_mod/pebblemon/model.glb` y el contrato del modelo en `contract.yaml`, obligatorio para un Digimon nuevo |
| **Añade un mapa** `example_mod:meadow` | Su fila en `data/maps.yaml` y su carpeta `map/example_mod/meadow/` con `data.yaml` y el fondo `background_day.png`. La salida 0 lleva a File City (`twna01`, salida 1) |
| **Sustituye un asset** | `field/warps.yaml` sustituye entero el del paquete `game`: el campo empieza en el mapa nuevo. Es una copia del de `packages/content/packs/game` con otro `start`, y solo vale para los tests |
| **Nombra lo que añade** | `text/en/example_mod.yaml` y `text/es/example_mod.yaml`, con las claves `digimon_names.pebblemon` y `map_names.meadow` |

Las IDs nuevas llevan el id del paquete como espacio de nombres (`example_mod:`), y las carpetas de sus assets lo
llevan como una carpeta más (`map/example_mod/meadow/`), así que las rutas siguen siendo `[a-z0-9_/]`.

### Los binarios

Los dos ficheros binarios los escribe [`make_example_mod.py`](https://github.com/Indie-Modding-Games/dw-engine/blob/main/packages/testing/mods/make_example_mod.py) (Python 3, sin dependencias):
`python3 packages/testing/mods/make_example_mod.py packages/testing/mods/example_mod`. Escribe siempre los mismos bytes.

- `background_day.png`: PNG indexado de 256x256 con cinco colores: hierba a cuadros, un camino horizontal y agua
  arriba.
- `model.glb`: un tetraedro de 4 vértices sobre un solo hueso (`bone_00`), en las unidades y ejes de los modelos de
  `dwx` (Y hacia abajo), con una textura PNG de 8x8 incrustada. Tiene las animaciones `anim_00` a `anim_04` que el
  campo pide a un compañero, cada una un balanceo de 2 ticks a 20 ticks por segundo que acaba en un bucle (los
  `extras` que lee `packages/engine/assets/src/model/ModelClips.cpp`). Cumple `contract.yaml` (un hueso raíz y esas animaciones).

Para cambiarlos basta con otro PNG o glTF que cumpla lo mismo; `dwx validate --with <base> --with packages/content/packs/game
packages/testing/mods/example_mod` dice si el paquete sigue valiendo.

### Dónde se usa

- `packages/session/tests/example_mod_tests.cpp`: las tablas componen, el campo entra en el mapa nuevo por un warp de un
  mapa original y sale por el suyo, una partida nueva empieza con el Digimon nuevo de compañero y los textos nombran
  lo nuevo en los dos idiomas. Con `DWE_CONTENT`, lo mismo sobre la base extraída con todos los sistemas del juego.
- `apps/dwx/tests/ValidateGamePackTests.cpp`: con `DWE_CONTENT`, `dwx validate` del mod sobre la base y el paquete `game`.
- `packages/testing/autotest/route-mod-map.yaml`: el juego con `--mods packages/testing/mods/example_mod` empieza en el mapa nuevo y sale a
  File City ([prueba vertical](../../guides/vertical-slice.md)).

## `ui_skin/test_contrast`

Un aspecto de la UI sintético en un mod de la capa `mods` que depende del paquete `game`: `skin.yaml` extiende el
aspecto `modern` y su `theme.rcss` cambia los colores en todas las pantallas, con el nombre del aspecto en los dos
idiomas (`localization/<idioma>/test_contrast.yaml`). Prueba que un mod añade un aspecto sin tocar el motor. Lo usan
`packages/engine/ui_rmlui/tests/Skin*Tests.cpp`, los tests de los ajustes de aspecto de `apps/game` y la ruta
`packages/testing/autotest/route-skins.yaml`.

## `game_mode/practice_mode`

Un mod sintético que solo añade un modo de juego, `practice` («Práctica»), con las reglas del original
(`modes/practice/mode.yaml`) y sus textos en español e inglés. Con él montado la partida nueva enseña la lista de
modos ([modes](../game/modes.md)); lo usa `route-game-modes.yaml` (`--mods packages/testing/mods/game_mode`).

## `collections_pack`

Añade cuatro medallas con listas de premio e imágenes (`collections_pack:first_steps`, `saver`, `hard_clear` y
`ember_champion`, por ganar la Ember Cup) y cuatro copas que se celebran todos los días: `collections_pack:fire_cup`
(novatos y campeones de fuego, con estandarte, la arena por id de modelo y rivales listados), `mega_cup` (solo
megas, para ver el rechazo del mostrador) y dos copas de curling, `rink_cup` (una liga de cuatro equipos) y `duel_rink_cup` (una partida rápida). Se juega con
`dwe-game --mods packages/testing/mods/collections_pack`; `route-collections-counter.yaml` las inscribe en el mostrador
de la arena y `route-collections-curling.yaml` juega la liga en la pista. Las imágenes son formas inventadas. Lo que puede escribir un
paquete está en [medallas, copas y cartas](../../modding/collections.md).

## `traits_pack`

Un conjunto de reglas, `traits_test`, que extiende el original con dos rasgos neutros (`sturdy` para el compañero
inicial y `quick_learner`, con sus nombres y descripciones en inglés y español), ventajas por nivel del jugador (una
por nivel listado) y un inicio en el nivel 3 del jugador. Llena la página de rasgos del menú del compañero y la pestaña de
ventajas de la página del jugador para las hojas de skins:
`dwe-game --mods packages/testing/mods/traits_pack --ruleset traits_test`. Las secciones se describen en
[conjuntos de reglas](../../architecture/rulesets.md#rasgos-traits).
