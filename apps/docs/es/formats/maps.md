# Mapas

Cómo lee `formats/map` los mapas de campo: el `.MAP` (cámara, luces, imágenes, sprites, entidades y colisión), el
`.TFS` (el fondo prerenderizado) y las tablas del ejecutable que los describen. Los nombres de campo son los del
decomp; un campo que el decomp no nombra se llama `unknownXX`, con XX su offset en el registro.

## Tablas del ejecutable

Se leen con `formats/exe` (ver [Tablas](tables.md)) y van al documento `maps`:

| Tabla | Entradas (US) | Contenido |
|---|---|---|
| `MAP_ENTRIES` | 255 × 16 | `MapEntry`: nombre de fichero, número de TIM de 8 y 4 bits, flags, puertas, baño y nombre de carga |
| `MAP_NAME_PTR` | 70 `char*` | nombres que se ven al cargar un mapa |
| `DOOR_MAPDATA` | 24 | `DoorStruct`: seis puertas con modelo (`DOOR\DOORnn.TMD`, −1 = ninguna), posición y giro |
| `TOILET_DATA` | 10 | rectángulo del baño (`posX1`, `posY1`, `posX2`, `posY2`) |
| `MAP_LIGHT_UPDATE_DATA` | 1 | objetos del mapa que se ven solo de día o de noche, y su disparador |

Bits de `MapEntry.flags` (`map.c: getMapSoundId`, `overworld.c: loadMapDigimon`, `map.c: updateTimeOfDay`):

| Bits | Significado |
|---|---|
| `0x1F` | sonido del mapa |
| `0x20` | ningún código conocido lo lee |
| `0x40` | hora fija: el fondo usa siempre la primera paleta y no hay fundido al cambiar la hora (`map.c: renderMap`) |
| `0x80` | la sección de entidades tiene registros de NPC |

Las entradas con nombre vacío no tienen fichero. La ruta del fichero es `\MAP\MAP<id / 15 + 1>\<nombre>.MAP` (o
`.TFS`) (`map.c: buildMapPath`, `mapFilePath`). Dos entradas del US comparten nombre de fichero; en el YAML la segunda
lleva el sufijo `_<índice>` en su id.

## `.MAP`

Empieza con una tabla de offsets `u32`, uno por sección, en este orden (`map.c: loadMap`):

1. configuración;
2. los TIM de 8 bits (`num8bppImages`);
3. los TIM de 4 bits (`num4bppImages`);
4. los sprites, solo si el mapa tiene alguna imagen;
5. las entidades;
6. la colisión.

El número de secciones depende de la entrada de `MAP_ENTRIES`, así que `readMapFile` recibe `MapReadOptions` con los
dos números de imágenes y el bit de NPC. Cada sección va de su offset al siguiente (la última, al final del fichero).
El lector comprueba que la tabla cabe, que los offsets crecen y que ninguno sale del fichero.

Un `.MAP` que ninguna entrada nombra dice parte de eso él mismo (`readMapFileShape`): el primer offset es el tamaño de
la tabla, y con él el número de secciones; cada sección de imagen empieza con un TIM cuyo modo dice si es de 8 o de 4
bits. `inferMapReadOptions` saca de ahí las opciones, pero solo si la sección de entidades acaba justo después de los
warps y el número de NPC: algunos mapas sin el bit de NPC guardan bytes detrás que el juego no lee, así que una
sección más larga no se puede decidir. En el US, el número de imágenes cuadra siempre con la entrada; el reparto por
modo cuadra en todos los mapas menos uno, que el juego carga con un TIM de 4 bits por el cargador de 8.

### Configuración

Todo `s32` (`map.c: loadMapSetup`):

- punto de vista y de referencia de la cámara (`GsRVIEW2`; el original dobla cada valor al aplicarlo);
- tres luces (`GsF_LIGHT`: dirección y color);
- el ambiente, que el original lee y no usa (siempre pone `0x800`);
- la distancia de proyección (`GsSetProjection`);
- dos regiones, que se comparan con `RAISE_DATA[compañero].favoredRegion`;
- ancho y alto del fondo en tiles y la rejilla de tiles, fila a fila, con −1 en las celdas vacías.

El original reserva 35 tiles; una rejilla mayor es un error.

### Imágenes

Los TIM son TIM estándar y se dejan como rango de bytes (`MapImageSection`: bits por píxel, offset y tamaño) para el
lector de imágenes. Los de 8 bits se cargan con `overworld.c: loadMapImage1` y los de 4 bits con `loadMapImage2`.

`loadMap` sube primero los de 8 bits y luego los de 4, en orden, cada uno con un solo `LoadImage` a su rectángulo de
VRAM, sin más comprobación: un TIM puede ocupar varias páginas (tunn05), media página (gias02, 128 × 256 texels de 8
bits) o unas pocas filas (gomi02 y betl04, 256 × 32 texels de 4 bits en (704, 216)), y uno posterior tapa lo que
cubre de otro anterior aunque sea de otra profundidad (en gomi02 el de 4 bits cae dentro de la página de 8 bits de la
x 640). En el US, 20 de los 241 mapas tienen alguno así. El motor hace lo mismo (`loadMapImages`): sube las entradas a
una VRAM del mapa y lee de ella las páginas.

### Sprites

`s16` con el número de sprites y los sprites, de 9 `s16` cada uno en este orden: `texX`, `texY`, `width`, `height`,
`someX`, `someY`, `someZ`, `clut`, `transparency` (`overworld.c: loadMapObjects`, `buildMapOverlayPrim`). `clut` −1 es
la paleta de 8 bits del mapa, 0–15 una CLUT de 4 bits y 16 o más una fila de 8 bits (`clut + 468`).

Después, un `s16` con el número de instancias (como mucho 188) y las instancias (`LocalMapObjectInstance`): 8 sprites
por fotograma (−1 termina la lista, −2 es un fotograma vacío), 8 duraciones, posición `x`, `y` en píxeles del fondo y
`flag` (1 = oculto, 0x80 = en coordenadas de pantalla).

El original guarda los sprites en `LOCAL_MAP_OBJECTS[180]` sin comprobar el número. Un mapa del US tiene más de 180 y
escribe más allá del array, así que el lector no pone límite a los sprites.

### Entidades

- **Warps** (`tamer.c: MapWarps`): seis listas de 10 `s16`: `spawnX`, `spawnY`, `spawnZ`, `rotation` (4096 = una
  vuelta), `targetMap` y `targetExit`. La salida `i` dice dónde aparece el jugador al entrar por ella y adónde lleva.
  Las salidas que no se usan tienen valores sin sentido, incluido `targetMap` fuera de `MAP_ENTRIES`.
- **Número de Digimon** (`s16`), que se guarda tal cual aunque el mapa no tenga NPC.
- **NPC** (`overworld.c: loadMapDigimon`), solo si la entrada tiene el bit `0x80`; como mucho 8. Cada registro son
  `s16`: 34 fijos (tipo, modo de seguimiento, posición, giro, alcance, `unknown12`, script, PV y PM, atributos, cerebro,
  `bits`, modo de carga, `unknown2A`, 4 técnicas y sus prioridades, punto de huida y número de puntos de ruta), 8
  secciones de IA y 3 por punto de ruta (como mucho 8). `unknown12` y `unknown2A` son `NPCEntity.unk2` y `unk1`.

### Colisión

100 × 100 bytes, fila a fila, una celda por cada 100 unidades del mundo (`map_collision.c`). 0 es libre, el bit `0x80`
es bloqueado y el resto de valores son disparadores. La sección tiene que medir exactamente 10 000 bytes.

Las arenas del torneo guardan la misma rejilla en `STDDAT\*.ATR`, 10 000 bytes sin cabecera que el original lee tal
cual en `MAP_COLLISION_DATA` (`std_setup.c: STD_loadArenaAssets`, `vs_scene.c: VS_loadArenaAssets`).
`collisionToYaml` escribe las dos igual.

## `.TFS`

El fondo prerenderizado (`map.c: readMapTFS`, `setupMap`, `updateTimeOfDay`):

1. `u32` que el original salta; en los ficheros US es `alto << 16 | ancho` del fondo en píxeles;
2. `u32` con el número de paletas (como mucho 31);
3. las paletas, de 256 colores `u16` en el formato de 15 bits de la consola;
4. los tiles, uno por celda no vacía de la rejilla y en su orden: un `u32` que el original salta (en el US,
   `fila * 128 << 16 | columna * 64`, la posición en VRAM) y 128 × 128 índices de 8 bits.

El número de tiles sale del tamaño del fichero, que tiene que ser un número entero de tiles.

La paleta 0 es el día, la 1 el atardecer y la 2 la noche; los mapas de hora fija usan solo la 0
(`map.c: updateTimeOfDay`). El original sube la paleta `i` a la fila `481 + i` de VRAM (`map.c: setupMap`) y copia a
la fila 480 la que toca. Las paletas después de la tercera solo se verían a través de un sprite del mapa cuyo `clut`
apunte a su fila (`clut + 468`); en los 3 mapas del US que las tienen ningún sprite lo hace, así que nunca se ven.
`setupMap` guarda además un puntero a cada paleta en `MAP_CLUTS`, que tiene 3 entradas: las que sobran pisan la
variable siguiente.

`composeBackgrounds` coloca los tiles en la rejilla del `.MAP` y da una `IndexedImage` (`ancho * 128` por `alto * 128`
índices y su paleta) por cada paleta; las celdas vacías quedan con índice 0, como el negro con que las limpia el
original. Falla si la rejilla tiene más celdas que tiles el fichero. `backgroundVariantName` da el nombre de cada
variante: `day`, `dusk`, `night` y después `palette3`, `palette4`...

## YAML

`mapToYaml` escribe un documento por mapa con el esquema `packages/content/schemas/map.schema.json`:

| Clave | Contenido |
|---|---|
| `camera` | `viewpoint`, `reference` y `projection` |
| `lights`, `ambient` | dirección y color de las tres luces; el ambiente |
| `regions` | `a` y `b` |
| `tiles` | `width`, `height` y `rows`: una cadena por fila con los números separados por espacios |
| `images` | bits por píxel, offset y tamaño de cada TIM |
| `objects` | `null` si no hay sección; si no, `sprites` e `instances` (los fotogramas, hasta el −1) |
| `warps` | las 10 salidas con `spawn`, `rotation`, `target_map`, `target_map_id` y `target_exit` |
| `digimon_count`, `npcs` | número guardado y registros de NPC, con `type_id` y `digimon` |
| `collision` | `width`, `height`, `encoding`, `legend` y `rows` |

Los números van tal como están en el fichero. Cuando un número apunta a otra tabla se escribe además su id de texto
(`target_map_id`, `digimon`), o `null` si cae fuera de la tabla: así no se pierde un valor sin sentido del original.

La colisión se escribe como 100 cadenas de 100 caracteres con una leyenda: `.` libre, `#` bloqueado y una letra o cifra
por cada valor de disparador, en orden de valor (`A`–`Z`, `a`–`z`, `0`–`9`). Si un mapa tuviera más de 62 valores de
disparador, `encoding` pasa de `legend` a `hex` y cada celda son dos cifras hexadecimales.

## En el motor

El motor no lee el `.MAP` ni el `.TFS`: lee lo que deja `dwx` por el VFS. `assets::MapDocument` es `map/<id>/data`
y `assets::MapTable` es `data/maps` (ver el [página de `assets`](../modules/engine/assets.md#mapas)). Guardan los
números como están; las conversiones al [espacio del mundo](../architecture/world-space.md) se hacen en
`map_document.hpp` y en ningún otro sitio:

| Dato | Original | Mundo |
|---|---|---|
| Posición (`spawn`, NPC, puertas) | `(x, y, z)`, Y hacia abajo | `(x, -y, -z)` (`toWorldPosition`) |
| Celda de colisión | columna `x / 100 + 50`, fila `50 - z / 100` (`map_collision.c: getTileTrigger`, `getModelTile`) | columna `floor(x / 100) + 50`, fila `floor(z / 100) + 50` (`collisionCellAt`) |
| Giro en Y | 4096 por vuelta; 0 mira a −Z, 1024 a −X, 2048 a +Z | `yaw = -giro * 2π / 4096`; un personaje con yaw 0 mira a +Z y `forwardOfYaw` da `(sin yaw, 0, cos yaw)` |

La celda: el original divide truncando y luego corrige los negativos, así que en las rectas exactas `x = -100 k` y
`z = 100 k` (en sus ejes) toma la celda vecina. El motor usa `floor` en todos los casos; la diferencia es de un punto
sin grosor.

El sentido del giro sale de `tamer.c: tamerTickWalkingState`: arriba en el mando da `getMapRotation() + 0x800`, y
`getMapRotation` es `_atan` del vector de la referencia al punto de vista de la cámara; en un mapa con la cámara
mirando a +Z (en el original), arriba da 2048 y el jugador se aleja de la cámara. Lo confirman los warps: en `twna01`,
la salida 1 (`rotation` 3072) aparece junto a sus celdas de warp, al oeste, y con 3072 mira al este, hacia dentro del
mapa.

La colisión: 0 es libre, cualquier valor con el bit `0x80` bloquea (`checkMapCollisionX/Z`) y el resto son
disparadores (`tamer.c: checkMapInteraction`): 51–79 llaman a un script al pisarlos, 80–109 al pulsar confirmar,
110–119 son los warps (el 110 + i lleva por la salida i de este mapa a `target_map` / `target_exit`) y 120 llama a un
script si el compañero tiene el bit 8 de `condition` (probablemente, que necesita el baño).
Esas bandas son las del original; el motor las lee de `field/triggers` del paquete `game`, así que un paquete puede
moverlas, y el campo, la capa de depuración del mapa y el editor de mapas usan las de la pila.
En el US solo aparecen 0, 51–86, 110–116, 120 y 128.

### Destino de una salida

Una salida nombra su destino dos veces: `target_map`, el índice crudo del original, y `target_map_id`, el id de
`data/maps`. `assets::resolveWarpTargets` (`map_warps.hpp`) decide adónde lleva al entrar en el mapa:

1. Un `target_map_id` que nombra un mapa de la tabla compuesta manda.
2. Si no, un `target_map` de 0 o más lleva al mapa **del original** con ese índice; nunca a uno que añade un paquete,
   cuyo índice lo pone el motor y depende de los paquetes montados.
3. Si no, la salida no lleva a ningún sitio y el campo la ignora.

El paquete de la base es el paquete propio del motor con la capa `base`: lo decide su origen y su capa, como los
demás derechos de la base ([tablas por entradas](../architecture/vfs.md#tablas-por-entradas)). Un mod que declara
`layer: base` cuenta como otro paquete.

| Caso | Paquete de la base | Otro paquete |
|---|---|---|
| Los dos y coinciden | válido (lo que escribe `dwx`) | válido |
| Los dos y nombran mapas distintos | error; el warp se desactiva | error; el warp se desactiva |
| Un id de un mapa y un `target_map` fuera de la tabla | error; el warp se desactiva | válido: manda el id |
| Solo `target_map_id` (`target_map: -1`) | error: la base escribe los dos | válido; así se llega a un mapa de un paquete |
| Solo `target_map` de un mapa (`target_map_id` `null` o ausente) | error | válido |
| `target_map_id` que no es ningún mapa y un `target_map` del original | error; el warp se desactiva | lleva al mapa del original con ese índice, pero `dwx validate` da el id como error y el juego avisa en el registro |
| `target_map_id` que no es ningún mapa y sin índice que lo sea | error | error |
| Sin id y un `target_map` fuera de la tabla, sin su disparador en la colisión | sin destino, como en el original | salida sin usar |
| Sin id y un `target_map` fuera de la tabla, con su disparador | sin destino, como en el original | **warp muerto**: error |
| `target_map: -1` sin id, sin su disparador (110 + i) en la colisión | salida sin usar | salida sin usar |
| `target_map: -1` sin id, con su disparador en la colisión | salida sin usar | **warp muerto**: error |

Un `target_map` fuera de la tabla de otro paquete incluye el número que el motor dio a un mapa de un paquete: ese
número depende de los paquetes montados y un paquete nunca lo escribe.

El warp muerto es lo que deja un editor que solo conoce los índices del original al guardar una salida hacia un mapa de
un paquete: escribe `-1` (o el número que el motor dio al mapa) y pierde el id. `dwx validate` lo da como error con el
mapa, la salida y su línea, y avisa de que el editor pudo perder `target_map_id`. En el juego, cada salida con un
problema se desactiva con un aviso en el registro que la nombra, salvo la de un id desconocido junto a un índice del
original, que sigue llevando a ese mapa; nunca se cae. Dos destinos que no coinciden desactivan el warp en cualquier
paquete, y `dwx validate` lo da como error.

### Mapas que añade un paquete

Un paquete puede traer mapas que el original no tiene. Su id es `<paquete>:<nombre>` y el juego necesita:

- **Datos:** `map/<paquete>/<nombre>/data.yaml`, con el mismo esquema que los demás.
- **Entrada:** una línea en `data/maps.yaml` del paquete con el id y **sin** `index`: el motor numera los mapas de
  los paquetes después de los del original, y ese número depende de los paquetes montados. `loading_name` es el
  índice del nombre de zona.
- **Fondo:** `background_<variante>.png` (PNG indexado, fichas enteras de 128 px, hasta 35) en su carpeta, o en la
  carpeta del mapa que nombra la clave opcional `assets_from` de sus datos. `assets_from: twna01`, por ejemplo, toma
  los fondos y texturas de `map/twna01/` sin copiarlos; `dwx` nunca la escribe.
- **Nombre:** el texto `map_names.<nombre>` de `text/<idioma>/<paquete>.yaml`; sin él, el juego enseña la clave.
- **Historia** (opcional): `map/<paquete>/<nombre>/story.lua`, con su `on_enter` (la cabecera del mapa: música, NPC)
  y sus secciones, las del script `0x8000 + <número del mapa>` ([Historia](../modding/new-maps.md#historia)).

Las salidas que llevan a un mapa así usan solo `target_map_id` con `target_map: -1`
([Destino de una salida](#destino-de-una-salida)). El candado de historia no cierra nunca un mapa de un paquete ni las
salidas hacia él. `dwx validate` (y `dwe-game --check-content`) da como error unos datos sin entrada en
`data/maps` («el juego nunca entra»), una entrada sin datos en ningún paquete y un mapa sin fondo. El editor de mapas
escribe todo esto de una vez ([Nuevo mapa](https://github.com/Indie-Modding-Games/dw-mapper/blob/main/docs/es/mapper.md#nuevo-mapa)); el paso a paso está en
[Añadir un mapa nuevo](../modding/new-maps.md).

### Figuras

La clave opcional `figures` de los datos de un mapa pone en él cosas sólidas con un modelo propio: una caja, una
estatua, una piedra que empujar. No son NPC: no tienen especie, no hay un límite de 8 y el original no tiene ninguna
(`dwx` nunca escribe la clave).

```yaml
figures:
  - id: crate_a                      # su nombre en este mapa, para la historia y las partidas guardadas
    model: my_mod:figure/crate       # un .glb estático, en unidades del mundo y con el origen en su pie
    position: {x: 312, y: 0, z: 2183}
    rotation: 2048                   # opcional; 4096 es una vuelta entera
    radius: 160                      # el círculo que bloquea
    section: 128                     # opcional; la sección del script del mapa que corre al confirmar delante
    pace: 20                         # opcional; unidades del mapa por fotograma del original (20 por segundo)
    stays: true                      # opcional; está donde se dejó al volver a entrar en el mapa
```

- Las celdas bajo una figura paran a todos, y la siguen mientras se desliza, junto con el camino que le
  queda. Las [órdenes de figuras](../modding/story.md#figuras) de la historia solo la mueven a donde cabe; a quien esté en
  el camino se le pone al lado.
- **Por defecto una figura vuelve a su sitio cada vez que se carga el mapa**, así que salir y volver a entrar siempre
  empieza el mapa de nuevo. Con `stays` está donde se dejó y la partida lo guarda (sección `figures`), también mientras el
  paquete no está montado. Si allí hay ahora una pared u otra figura, vuelve a su sitio.
- En cooperativo el anfitrión dice dónde están las figuras, para todos
  ([exploración libre](../architecture/coop-free-roam.md)).

#### Un lugar, dos mapas

Un lugar con un mapa de día y otro de noche tiene las mismas figuras en los dos si el segundo dice de quién son:

```yaml
figures_of: my_mod:hall_day          # en los datos de my_mod:hall_night, en vez de `figures`
```

- Son las mismas figuras: una que se queda (`stays`) donde se empujó de día está allí de noche, también en la partida
  guardada y en cooperativo, incluso con un jugador en cada mapa. Sus sitios se guardan con el mapa que las declara.
- Sus secciones son los números del script del mapa donde está el jugador, así que los dos scripts las necesitan.
- `dwx validate` pide un mapa del mismo paquete que declare `figures` y no tenga a su vez `figures_of`. El mapa que lo
  nombra no tiene ninguna propia, tampoco de un parche (parchea el que las declara). Las paredes, las salidas y las celdas
  de paso de los dos tienen que coincidir en todo sitio al que un empujón o una monta pueda llevar una figura.
- En el juego, un mapa cuyo `figures_of` no carga no tiene figuras, y sus sitios se conservan.

#### Empujar una figura

Con `push` el jugador mueve la figura caminando contra ella medio segundo, con cualquier mando:

```yaml
    push:
      steps: [{x: 0, z: 625}, {x: 625, z: 0}]   # cuánto avanza de un empujón; se toma el paso hacia el que empuja
      section: 160                              # opcional; la sección del script que corre cuando ha llegado
```

- Se mueve un paso entero o nada. El camino tiene que estar libre de paredes, figuras y personajes.
- Nunca queda sobre una salida o una celda de paso, ni donde dejaría a un jugador sin camino hasta una.
- La sección corre en el juego de quien empujó, cuando está libre. Si sale antes del mapa no corre, así que un
  rompecabezas también mira sus figuras al entrar en el mapa. Si todos los pasos son múltiplos de una medida, las figuras no salen de
  su cuadrícula.

#### Montar una figura

Con `ride` el jugador puede sentarse en la figura y moverla desde allí. Cuándo lo decide la historia, con
[`story.ride_figure`](../modding/story.md#figuras), casi siempre en la propia `section` de la figura:

```yaml
    hop: 250                                  # opcional, se monte o no: se mueve en un arco así de alto
    ride:
      seat: {x: 0, y: -348, z: 130}           # desde el pie de la figura: arriba y delante son negativos, así que esto es detrás
      clip: 12                                # opcional; el clip del jugador allí arriba
      steps: [{x: 625, z: 1250}, {x: -625, z: 1250}]   # adónde puede llevarla, desde donde está
      mark: my_mod:figure/mark                # se dibuja en cada sitio al que podría ir
      chosen: my_mod:figure/mark_chosen       # y en el que se elegiría al confirmar
      section: 161                            # opcional; la sección del script que corre cuando ha llegado
```

- Las teclas de dirección o el stick eligen un sitio, confirmar va hasta él y cancelar baja al jugador junto a la
  figura. Si se camina con el ratón, un clic elige el sitio y otro va. La cámara mira a medio camino del elegido.
- Cae donde podría quedar una figura empujada, pero lo que haya por el camino no importa: para pasar por encima de
  otras se le da `hop`. Las marcas se dibujan sobre el suelo, así que basta un modelo fino.
- El día sigue corriendo, el compañero espera donde está y el menú del jugador no se abre hasta que baja. En una figura
  monta un solo jugador a la vez, y nadie más la empuja mientras tanto.
- El paseo termina al cambiar de mapa, al empezar un combate o una escena del compañero (hacer caca, dormirse), que lo
  encuentra en el suelo junto a la figura. Una partida guardada mientras tanto también carga con él allí. Un guion no lo
  termina: hay que llamar a `story.leave_figure()` antes de una caminata.

### Marcas de la entrada

Algunas cosas el original las decide con listas de mapas de su ejecutable, en las que un mapa añadido nunca está. Su
entrada de `data/maps.yaml` puede decirlas con claves opcionales (`assets::MapEntry`); sin ellas el mapa es como
cualquier otro:

| Clave | Por defecto | Qué hace | Lista del original |
|---|---|---|---|
| `concave` | `false` | Un NPC con pared en la línea recta desde el jugador o desde el partner no se une a un combate ([combate](../modules/game/battle.md)) | `isScreenConcave` (`joining.concave_maps` del ruleset) |
| `mist` | `false` | El mapa se dibuja con la niebla, que el disparador `0x94` despeja, como las pantallas con niebla | pantallas de `renderMist` |
| `arena` | ninguna | La arena del torneo (desde 0, en el orden de `arena.arenas` del ruleset) en la que se lucha una copa en este mapa; una fuera de rango se ignora | `second_arena_map` del ruleset |
| `climate` | ninguna | La zona de clima del mapa, por el id de una zona de `field/weather.yaml` ([clima](../modules/game/weather.md#reglas-por-zona)) | ninguna |
| `finished_picture` | lo que diga su paquete | El fondo del mapa es una imagen terminada y se muestra tal como se dibujó ([`map_pictures`](../modding/packs.md#imágenes-terminadas)); `false` deja encima los retoques del juego | ninguna |
| `toilet_points` | ninguna | El baño propio del mapa: `{x1, z1, x2, z2}`, en los ejes del original, o una lista si tiene varios (el compañero va al que tiene más cerca): `[{x1, z1, x2, z2}, {x1, z1, x2, z2}]`. El compañero corre al primer punto y luego al segundo, donde lo usa. Va antes que el que nombra `toilet`; la colisión del mapa sigue necesitando el disparador del baño (120) en las casillas de delante | `TOILET_DATA` |

```yaml
- {id: "example_mod:swamp", filename: "", images_8bpp: 0, images_4bpp: 0, flags: 128, sound_id: 4,
   fixed_time_of_day: false, has_npcs: true, doors: null, toilet: null, loading_name: 0, concave: true, mist: true}
```

Una tienda no necesita clave: el motor abre la tienda donde una sección de la historia la pida (`shop_maps` de
`data/shops` solo lista los mapas del original).

## Parches

Un paquete no tiene que copiar el `map/<id>/data` entero para cambiar una salida o mover un NPC: puede traer
`map/<id>/patch.yaml` (`map/<paquete>/<nombre>/patch.yaml` para el mapa de otro paquete) con solo lo que cambia
([esquema](https://github.com/Indie-Modding-Games/dw-engine/blob/main/packages/content/schemas/map_patch.schema.json),
`packages/engine/assets/src/AssetsMapPatch.hpp`):

```yaml
camera: {projection: 1900}       # los campos de la cámara que cambia
regions: {a: [1, 9, -1, -1]}    # las listas de regiones que cambian, cada una entera
lights:
  - {index: 1, color: {r: 200, g: 180, b: 160}}
warps:                           # por número de salida (su `exit`)
  - exit: 2
    target_map: -1
    target_map_id: example_mod:meadow
    target_exit: 0
npcs:                            # por posición en la lista, desde 0
  - index: 0
    position: {x: 1200, y: 0, z: -800}
    waypoints: []
npcs_add:                        # NPC enteros, después de los del dato
  - {type_id: 1, script_id: 16, position: {x: 0, y: 0, z: 0}, ...}   # todas las claves de `npcs`
figures_add:                     # figuras enteras, después de las del dato
  - {id: crate_a, model: my_mod:figure/crate, position: {x: 312, y: 0, z: 2183}, radius: 160}
objects:
  sprites:   [{index: 0, clut: 3}]
  instances: [{index: 2, flag: 1}]
  sprites_add:                   # sprites enteros, después de los del dato
    - {tex_x: 256, tex_y: 0, width: 64, height: 64, position: {x: 450, y: 0, z: -1060}, clut: 20, transparency: 1}
  instances_add:                 # instancias enteras; `sprite` 0 es el primero de los sprites_add de este parche
    - {frames: [{sprite: 0, time: 12}, {sprite: -2, time: 12}], x: 480, y: 260, flag: 1}
door_turns:                      # cómo gira la historia una puerta del juego de puertas del mapa
  - {index: 0, movement: hinge, amount: 1056}
collision:
  cells:                         # rectángulos de celdas con un valor crudo
    - {column: 40, row: 50, width: 3, height: 2, value: 128}
    - {column: 41, row: 51, value: 0}
```

- **Cada cambio nombra una entrada** que el dato ya tiene (una salida por su `exit`; una luz, un NPC, un sprite o una
  instancia por su posición) y da solo los campos que sustituye, con las mismas claves que el dato. Cada campo se
  sustituye **entero**: un vector, la lista de `waypoints` o los `frames` de una instancia. Una salida, un NPC o un
  índice que el dato no tiene es un error. El dato tiene siempre sus 10 salidas, así que un parche «añade» una dando
  destino y celdas a una salida sin usar.
- **`npcs_add`** pone registros de NPC enteros (todas las claves de los `npcs` del dato) después de los del dato, una
  vez aplicados los cambios de `npcs`; el mapa tiene como mucho 8 en total. Varios parches añaden en el orden de la
  pila. Un mod que quita NPC sigue trayendo el `data` del mapa entero (el [mapper](https://github.com/Indie-Modding-Games/dw-mapper/blob/main/docs/es/mapper.md#editar)
  lo guarda así solo). Un NPC añadido aparece como los demás: cuando una sección de la historia lo hace aparecer con
  `story.spawn_npc`.
- **`figures_add`** pone [figuras](#figuras) enteras después de las del dato; un `id` que el mapa ya tiene es un error.
- **`sprites_add` e `instances_add`** ponen sprites e instancias enteros (todas las claves de los del dato) después de
  los del dato. Los fotogramas de una instancia añadida cuentan los sprites desde el primero de los `sprites_add` del
  mismo parche, así que dos paquetes pueden añadir a un mapa sin conocerse; un sprite que el parche no añade es un
  error. Los píxeles vienen de las páginas `texture8` o `texture4` que el paquete trae para ese mapa, en una página de
  VRAM que no use otra entrada. El lugar de una instancia añadida, el que recibe `story.set_obj_visibility`, va después
  de las del dato y de las de los parches de debajo.
- **`door_turns`** dice cómo mueve `story.rotate_3d_object` una puerta del juego de puertas del mapa cuyo modelo el
  original no mueve nunca (sin él, esa puerta se queda quieta): `index` en el juego, `movement` (`hinge` sobre su propio
  eje vertical, `lift`, `slide_x`, `slide_z`) y `amount`, cuánto la lleva un giro hacia 1 (4096 es una vuelta entera en
  una bisagra; en los demás, unidades del mapa). Lleva el ritmo del original. Las puertas de la base no lo necesitan: cada
  modelo ya tiene su movimiento. Una puerta girada vuelve a su sitio al entrar otra vez en el mapa, como en el original:
  una historia que la deja abierta la gira en la sección que corre al entrar.
- **La colisión** se da entera en `collision.grid` (con la forma de la `collision` del dato) o por rectángulos en
  `collision.cells` (columna y fila de la primera celda, `width` y `height` de 1 por defecto, y el valor crudo: 0 libre,
  el bit `0x80` bloqueado, otro un disparador). Los rectángulos se aplican después de la rejilla, en orden. La rejilla
  de un parche deja sin efecto los rectángulos de los parches de debajo.
- **El orden es el de la pila.** Se aplican los parches del paquete cuyo `data` gana y de todos los que están encima,
  de abajo arriba; si un paquete trae `data` y `patch`, primero su dato. Un parche de un paquete que está debajo del
  `data` que gana se deja fuera: se escribió para otro dato, cuyas posiciones pueden no ser las mismas
  (`mapPatchSources`). Un parche sin el `data` de su mapa en ningún paquete es un problema de `dwx validate`.
- **Los valores se comprueban al aplicar**: tras cada parche el documento se vuelve a leer con el lector estricto del
  dato, así que un valor que no vale es un error que nombra el fichero del parche y su línea. En el juego, un mapa con
  un parche que no se puede aplicar no carga, igual que un `data` roto.
- **Una salida cambiada es del paquete que la parchea** a efectos de [su destino](#destino-de-una-salida): un mod que
  parchea una salida de un mapa de la base puede llevarla a su mapa solo por id (`target_map: -1`), y `dwx validate` da
  sus problemas en la línea del parche. Un parche de un paquete del motor de la capa base sigue la regla de la base.

Lo ven todos los que leen mapas, porque todos pasan por `loadMapDocument`: el campo del juego y la vista previa de
mapas (`render::loadMapSceneData`), las pruebas de rutas y de la simulación y `dwx validate`, que comprueba cada parche contra su esquema (los de todos los paquetes, no solo el
de arriba), lo aplica como el juego y busca los warps muertos del mapa ya parcheado. El editor de mapas
([mapper](../modules/apps/mapper.md), en Rust, en [dw-mapper](https://github.com/Indie-Modding-Games/dw-mapper)) aplica los parches con las mismas reglas (su crate `dwe-map`,
con pruebas que repiten las del motor) y dice en su panel qué paquetes parchearon el mapa. En el juego que corre,
`reload_map` del [canal de control](../guides/remote-control.md#edición-de-mapas-en-vivo) vuelve a leer el mapa con
sus parches, y la línea `field: entered ...` del log nombra los paquetes que lo parchearon. La regla de esquema
`map_patch: [map/*/patch, map/*/*/patch]` la declara el paquete `game`; un mod que se valide sin él la declara en su
`pack.yaml`, como hace con `map: [map/*/*/data]` para sus mapas.

**Puertas y baño.** No están en el `data` del mapa sino en `data/maps` ([tablas por
entradas](../architecture/vfs.md#tablas-por-entradas)), que se compone entrada a entrada solo en `maps`: la entrada de
un mapa dice qué juego de puertas (`doors`) y qué baño (`toilet`) usa, por su índice en las secciones `doors` y
`toilets`, y esas dos secciones se sustituyen enteras por las del paquete de más arriba que las trae. Así, un mod
que quiere que un mapa use otro juego de puertas o de baño que ya existe trae solo la entrada de ese mapa con el índice
cambiado; uno que quiere mover una puerta o un punto del baño, o añadir un juego nuevo (al final, con el siguiente
`index`), trae la sección `doors` o `toilets` entera, copiada de la base y editada. Dos mods que traen la misma sección
no se suman: gana el de más arriba. El mapper guarda así las puertas y el baño que se editan: la sección entera y, si el
conjunto lo comparten otros mapas, uno nuevo con la entrada del mapa cambiada.

Un baño tiene un camino más simple: la propia entrada del mapa puede traer sus dos puntos en `toilet_points`, y así no se
comparte nada. Un mapa con varios baños los pone en una lista, y el compañero va al más cercano:

```yaml
toilet_points: {x1: -1400, z1: 900, x2: -1400, z2: 1100}
# o
toilet_points: [{x1: -1900, z1: 900, x2: -1900, z2: 1100}, {x1: -1400, z1: 900, x2: -1400, z2: 1100}]
```

Cualquier número de mods puede tener baños en sus propios mapas de esta forma.

## Cómo se dibuja

Lo que hace el original para dibujar un mapa de campo, que es la especificación del render de mapas del motor
([ADR 0020](../adr/0020-map-camera-and-depth-layers.md), [`packages/engine/render`](../modules/engine/render.md)).
`W` y `H` son el ancho y el alto del fondo en tiles de 128 píxeles.

### Cámara

- La cámara de un mapa **no se mueve**. `map.c: loadMapSetup` llena `GS_VIEWPOINT` con el punto de vista y el de
  referencia del fichero **multiplicados por 2** (`<< 1`), y llama a `GsSetProjection` con la distancia de proyección
  tal cual. `rz` y `super` valen 0 y el plano cercano es 100 (`main.c: view_init`). El bucle del juego vuelve a aplicar
  la misma vista cada fotograma; solo el modo versus mueve la cámara.
- La vista de `GsSetRefView2` mira de `vp` a `vr` sin giro sobre su eje: es un *look-at* con la Y del original
  (hacia abajo) como "abajo" de la pantalla. En el mundo del motor es el *look-at* de siempre con +Y arriba.
- La pantalla es de 320 × 240 sin entrelazar (`GsInitGraph(320, 240, ...)`), con píxeles cuadrados para el cálculo:
  la misma `H` vale en los dos ejes. La GTE proyecta con desplazamiento 0 (`sx = H · Xv / Zv`, `sy = H · Yv / Zv`)
  y el centro de la pantalla lo pone el desplazamiento de dibujo de la GPU (`GsSetOrign`).

### Fondo y desplazamiento

- Los tiles del `.TFS` se dibujan como `POLY_FT4` de 128 × 128 en la última posición de la tabla de orden (`0xFFF`):
  detrás de todo (`map.c: renderMap`, `setPosDataMapTile`). Una celda vacía (−1) sale negra.
- `map.c: setupMap`, `initializeDrawingOffsets`, `tickCameraFollowPlayer` y `updateDrawingOffsets` mueven a la vez
  la esquina visible del fondo (`cameraX`, `cameraY`) y el desplazamiento de dibujo, y siempre mantienen
  `cameraX + DRAW_X = W · 64` y `cameraY + DRAW_Y = H · 64`. De ahí sale la relación exacta entre el mundo y el fondo:

  ```
  píxel del fondo = (sx + W · 64, sy + H · 64)
  ```

  Es decir: el punto de referencia `vr` cae en el centro del fondo, y el fondo entero es la imagen de **una sola
  cámara fija** con su centro óptico en el centro del fondo. La pantalla es una ventana de 320 × 240 sobre esa imagen;
  moverla desplaza igual el fondo, los sprites y los modelos (para los modelos es un desplazamiento del centro óptico,
  no un giro de la cámara).
- La ventana sigue al jugador sin zona muerta ni suavizado:
  `cameraX = clamp(W · 64 + sx(jugador) − 160, 0, W · 128 − 320)`, y lo mismo en Y con 120 y 240. Solo se mueve
  mientras el jugador anda con la cruceta; los scripts la mueven con `moveCameraByDiff` y `createCameraMovement`.
  La vuelta al centro tras un borde (`updateDrawingOffsets`) solo mira la dirección pulsada de la cruceta, así que en
  un borde la ventana puede quedar algo descentrada; el motor no lo copia.
  El original aplica el desplazamiento un fotograma tarde, sin que se desalineen fondo y modelos.

### Capas de profundidad

- Los sprites del mapa (`LOCAL_MAP_OBJECTS`) son recortes del fondo que se vuelven a dibujar **por delante** de los
  modelos que pasan por detrás. `someX`, `someY` y `someZ` son un punto del mundo (en las unidades del fichero, sin
  doblar) que solo sirve para su profundidad.
- `overworld.c: calcMapObjectOrder` calcula una vez, al cargar el mapa, la posición de cada instancia en la tabla de
  orden: proyecta el punto del primer sprite válido de sus fotogramas y toma `orderValue = SZ >> 4`, entre `0x23` y
  `0xFF6` (`0x1000` o más da `0xFF6`); si `someY` es 10 000 da `0xFFE` (justo delante del fondo), y las instancias con
  el bit `0x80` dan `0x1E`.
- Los modelos se ordenan por polígono (`GsSortObject4J` con desplazamiento 2 y `ZSF4 = 0x100`): su posición es
  `SZ medio >> 4`. Un índice mayor se dibuja antes. Un sprite tapa un polígono cuando
  `SZ medio >> 4 > orderValue`: el sprite equivale a un plano a la distancia `orderValue · 16` de la cámara.
- `overworld.c: renderMapOverlays` dibuja cada instancia visible (`flag` distinto de 1) en `inst.x − cameraX`,
  `inst.y − cameraY`, con el tamaño del sprite, y avanza su animación una vez por fotograma del juego (el campo va a
  20 fotogramas por segundo: `VSync(3)` en `main.c: gameLoop`). Un fotograma −2 no dibuja nada pero cuenta su tiempo.
  Las instancias ocultas también avanzan. El bit `0x80` (nieve, en unos pocos mapas) dibuja en coordenadas de
  pantalla con posiciones aleatorias.
- Textura (`overworld.c: buildMapOverlayPrim`): la página es `384 + (texX / 256) · 128` en VRAM para 8 bits y
  `384 + (texX / 256) · 64` para 4 bits, con `u = texX % 256`, `v = texY`. La paleta:
  - `clut` −1: la fila 480, es decir, la paleta del fondo que toca por la hora;
  - `clut` 0–15: la fila `clut` de la CLUT del **primer** TIM de 4 bits, que `loadMapImage2` sube por filas a
    `(fila · 16, 486)`; las CLUT de los demás TIM de 4 bits no se suben;
  - `clut` 16 o más: la fila `clut + 468` de VRAM. Ahí está la CLUT de un TIM de 8 bits que vaya a esa fila
    (`loadMapImage1` sube todas menos las de la fila 480, que manda el `.TFS`) o, si no, la paleta `clut − 13` del
    `.TFS` (la fila `481 + i`). Si varios TIM de 8 bits van a la misma fila, cada subida pisa la anterior, así que
    queda la CLUT del **último**: en `yaka25` (la estatua), `gias05`, `tend01` y `tend02` dos TIM comparten la fila
    484 y los sprites leen la del segundo (#462).
- `transparency` 4 es opaco; 0–3 son los modos semitransparentes de la consola (media, suma, resta, suma de un
  cuarto), que solo afectan a los colores con el bit STP (`renderMapOverlays` marca la primitiva semitransparente
  cuando no es 4). El color `0x0000` no se dibuja nunca. En los `.TFS` del US 71 de 242 tienen colores con STP (en
  `twna01`, 506 de los 768 de sus tres paletas; en `room08`, ninguno). El truco habitual es el negro `0x8000` (negro
  con STP) alrededor del recorte en modo suma: sumar negro no cambia nada, así que el recorte no tiene borde.
- El motor guarda el STP en el alfa (`colorFromOriginal`: 128 con STP, 255 sin él, 0 para `0x0000`) y dibuja un
  sprite semitransparente en dos pasadas, sus texels sin STP opacos y los que lo tienen con su mezcla. Las paletas
  del `.TFS` llegan como PNG, que no guarda el STP; el único color que se puede recuperar es el negro opaco, que solo
  puede ser `0x8000` (`paletteFromPng`). Con eso los sprites con `clut` −1 salen exactos en 97 de los 100 mapas del
  US que los tienen semitransparentes; en `fact11a`, `gias06b` y `miha01` las paletas tienen además otros colores con
  STP que hoy se dibujan opacos, hasta que `dwx` guarde las paletas del `.TFS` con su bit STP.

### Hora del día

`map.c: updateTimeOfDay`: de 6:00 a 15:59 la paleta 0 (día), de 16:00 a 19:59 la 1 (atardecer) y el resto la 2
(noche); al atardecer las luces pierden un 30 % de verde y azul y de noche la mitad de todo. Los mapas de hora fija
(`0x40`) usan siempre la 0 y no tocan las luces. El cambio de paleta empieza justo a las 6:00, 16:00 y 20:00
(`map.c: renderMap`, salvo en los mapas de hora fija) y es un fundido de 25 fotogramas
(`map.c: tickDaytimeTransition`) a escalones: cada color avanza 1/6, 1/5, 1/4, 1/3 y 1/2 del camino desde la paleta
de partida, cinco fotogramas cada uno, y al final salta a la nueva; las luces cambian de golpe al final. El fundido
se para mientras el juego no está en el campo (`GAME_STATE` distinto de 0). El reloj y su ritmo están en la
[ficha del campo](../reference/field.md#hora-del-día). `light_updates` en `data/maps` dice qué
instancias se ven solo de día o solo de noche (`utils2.c: updateMapLightState`).

## Comprobación con el disco

Con `DWE_EXE_SAMPLE` y `DWE_MAP_DIR` (la carpeta `MAP` del disco US), `packages/formats/tests/real_data_tests.cpp` lee todas las
entradas con fichero, compone sus fondos y comprueba el YAML contra el esquema. En el US: 244 entradas tienen nombre de
fichero, 3 de ellas no están en el disco y las otras 241 se leen sin errores (216 con NPC); todas las colisiones caben
en la leyenda, con como mucho 26 valores distintos. En 24 mapas las opciones sacadas del fichero leen lo mismo que
las de su entrada; 1 mapa sin el bit de NPC tiene bytes detrás de los warps. Salen 512 fondos: 108 mapas con 1 paleta, 130 con 3, 1 con 4 y 2
con 5. Ninguna entrada usa el bit `0x20`.

## Lo que no se sabe

- El bit `0x20` de los flags.
- Un mapa del US de una sola paleta no tiene el bit de hora fija.
- `unknown12`, `unknown2A`, `followMode` y `bits` de los NPC.
