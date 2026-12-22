# dwx

La herramienta de assets: lee la imagen del disco del usuario, extrae el paquete `base` y lo comprueba, cocina y
empaqueta paquetes y los valida ([tubería de assets](../../architecture/assets-pipeline.md)). Es el único
programa que lee imágenes de disco (regla 2 de [dependencias](../../architecture/dependency-rules.md)). El código
es un módulo (`dwe::dwx`) para que lo enlacen los tests; `src/main.cpp` es la línea de comandos (`dwx` sin argumentos
la explica).

## El primer arranque del juego (`dwx identify`, `dwx extract --progress`)

La pantalla de primer arranque del juego ejecuta `dwx identify <imagen>`, que
escribe `supported <versión>` (sale con 0), `other-version <versión>` para una versión conocida de otra región cuyas tablas
no están localizadas (3; hoy `eu`, `jp` y `jp_rev1`, que se reconocen por la huella del ejecutable) o `unknown -` (1), y 2 si la imagen no se puede leer. Después ejecuta `dwx extract --progress`, que además
del informe escribe en la salida de error una línea `progress <porcentaje> <paso>` por cada cambio (`read`,
`extract` del 2 al 80 por archivos leídos, `write`, `check`, `upscale`, `done`). Los dos los prueba
`tests/identify_tests.cpp`.

## El disco del juego de cartas

`dwx identify` también reconoce el disco del juego de cartas y añade una tercera palabra, `supported us duel` (0) u
`other-version eu duel` / `other-version jp duel` (3); la salida del primer juego no cambia. `dwx extract` elige los
extractores según el juego (`duelExtractors()` en `src/DuelExtractors.cpp`) y escribe el paquete `duel_base`
(`duelPackSpec()`, por defecto `content/duel_base`) en lugar de `base`. Una carpeta cuyo `pack.yaml` nombra otro paquete
se rechaza incluso con `--force`, las recetas de escalado incluidas solo se ejecutan para `base` y `dwx extract --cache`
rechaza el disco de cartas (una entrada de la caché solo guarda el paquete base). Solo se extrae la versión US; la
estructura y el paquete están en [Disco del juego de cartas](../../formats/card-duel.md).
`tests/DuelExtractorsTests.cpp` construye las unidades en memoria, comprueba el paquete con `dwx validate` y lo carga
con el cargador del duelo de cartas; con `DWE_CARD_DISC` extrae el disco real.

## Cocinar y empaquetar con avance (`dwx cook --progress`, `dwx pack --progress`)

Con `--progress` al final, `dwx cook` y `dwx pack` escriben en la salida de error una línea
`progress <porcentaje> <paso>` (`cook` o `pack`) cada vez que cambia el porcentaje de ficheros cocinados o copiados, o escritos en el
`.pak`. Lo que la caché ya tiene no cuenta, así que un segundo `dwx cook` sin cambios no escribe ninguna. Los scripts
de empaquetado los usan para los paquetes del equipo (`packages/tooling/package/cook_team_packs.sh`). Lo prueban
`tests/CookPackTests.cpp` y el test de avance de `packages/engine/assets/tests/pak_tests.cpp`.

## Cocinar a un `.pak` de una vez (`dwx cook-pak`)

`dwx cook-pak <carpeta del paquete> -o <fichero.pak> [--progress]` es lo que usan el lanzador y la pantalla de primer
arranque para dejar el paquete `base` en un solo `base.pak` ([ADR 0017](../../adr/0017-cooking-and-pak-files.md)):

1. Cocina el paquete en `<fichero.pak>.cook`, al lado del archivo (`dwx cook`, con su caché).
2. Lo empaqueta en `<fichero.pak>.partial` (`dwx pack`).
3. Comprueba el archivo: cada entrada se relee y coincide con su SHA-1, el manifiesto es el del paquete, tiene los
   mismos ids de asset que la carpeta de origen y el motor abre cada asset montándolo solo, como `dwx extract` comprueba
   la extracción (`assets::checkContent`).
4. Solo entonces le da su nombre (sustituye al que hubiera) y borra la carpeta cocinada.

Nunca toca la carpeta de origen: borrarla es cosa de quien lo llama, después de que `dwx cook-pak` acabe bien. Si
falla, el `.partial` se borra, el `.pak` anterior se queda y la carpeta cocinada también, para el siguiente intento.
Como esa carpeta es un paquete con el mismo id, el archivo tiene que ir fuera de las carpetas que monta el juego
mientras se cocina (el lanzador usa `<datos>/content.partial` o `<datos>/content.convert`).

Con `--progress` escribe `progress <porcentaje> <paso>` en la salida de error, con el porcentaje del trabajo entero:
`cook` hasta el 80, `pack` hasta el 95, `check` y `done` en el 100. Lo prueban `tests/cook_pak_tests.cpp`, entre ellos
una instalación desde cero con un disco sintético que acaba solo con `base.pak` y que el juego monta.

## La caché de desarrollo (`dwx extract --cache`)

Con `--dev-assets` y `disc_image`, el juego y `dwe-sim` ejecutan `dwx extract --cache <carpeta> <imagen>` y montan la
carpeta que `dwx` escribe en su salida estándar, lo único que escribe allí
([assets de desarrollo](../../architecture/development-assets.md#leer-el-disco-en-el-juego)). `disc_cache.hpp`
tiene la clave (`<sha1 del disco>-v<ExtractorVersion>`), la entrada que se escribe en una carpeta temporal y se
renombra a su sitio, el borrado de las entradas de versiones anteriores del mismo disco y el aviso de las carpetas
temporales de más de 24 horas.

Una entrada es una carpeta real con su `dwx-cache.yaml`: la caché nunca sigue un enlace (ni para usar una entrada ni
para borrarla), y lo que tenga el nombre de una entrada sin serlo (un enlace, un fichero, una carpeta sin su registro)
se borra y se extrae de nuevo. Antes del renombrado, `dwx` vuelca al disco (`fsync`) cada fichero y carpeta de la
entrada, y después la carpeta de la caché, para que un corte de luz no deje una entrada a medias con su nombre
definitivo. En Windows no se puede volcar una carpeta, así que ahí se confía en NTFS.

### Cuándo subir `ExtractorVersion`

`ExtractorVersion` (`packages/engine/assets/src/AssetsExtractorVersion.hpp`, compartida con el juego) es la
versión de lo que `dwx extract` escribe; el juego vuelve a leer el disco del jugador cuando su contenido instalado
es de otra versión. **Súbela en el mismo commit
que cambie la salida para el mismo disco**: un extractor nuevo o cambiado, otro nombre o formato de un fichero, otro
`pack.yaml` o informe de cobertura. Si no, la caché de los demás sigue sirviendo la salida vieja sin avisar.

El test «the extractor's output for the synthetic disc matches the fingerprint of its version»
(`tests/disc_cache_tests.cpp`) lo vigila en parte: extrae un disco sintético que llega a varios extractores (arranque,
imágenes TIM, colisión de arenas, guiones, efectos, modelos) y compara la huella de lo que escribe. Cuando falla con
«bump ExtractorVersion and update the fingerprint»:

1. sube `ExtractorVersion`;
2. añade al final de la tabla `Fingerprints` una fila con la versión nueva y la huella nueva (la del mensaje del
   test). La tabla solo crece: nunca se edita una fila, y otro test comprueba que las versiones suben y que cada una
   tiene su propia huella, así que una versión nunca nombra dos salidas distintas.

El disco sintético no tiene las tablas de un ejecutable conocido, así que los extractores que las necesitan (mapas,
modelos de Digimon, textos del ejecutable...) no cambian la huella: si cambias uno de ellos, sube la versión igual
y añade la fila con la huella anterior y `.unseenBySyntheticDisc = true` (la versión 5, los warps de conversación y
de transporte, es así). Haz lo mismo cuando solo cambia lo que `dwx cook-pak` escribe del paquete base (la versión 18, las
hojas de las técnicas que siguen en PNG): los jugadores tienen el paquete cocinado, y esta versión es la que hace que el
launcher y el juego vuelvan a leer su disco. El test de la tabla acepta esa huella repetida solo en una fila marcada.

## `dwx upscale` y las recetas incluidas

```sh
dwx upscale <receta.recipe.yaml> <carpeta de un paquete | carpeta de contenido> -o <carpeta>
```

Agranda imágenes indexadas de los paquetes con el paso integrado `index_scale` y las escribe, con su `_meta.yaml` y
`scale: k`, en un paquete de capa `remaster` con el id de la receta. Las imágenes conservan su asset id, así que el
paquete tapa a la base sin tocar nada más. Lee un formato pequeño de receta
([alta definición](../../architecture/high-definition.md#dwx-upscale-y-recetas)): `recipe: 1`, `id`,
`asset_type` (`ui` o `icon`), `select.include` con ids de asset, `scale` y un único paso `builtin: index_scale` con
`params.mode` (`edge` o `nearest`). Sin proveedores, modelos ni red: los mismos bytes en cualquier máquina.

- Lee los paquetes de la carpeta dada, sin contar la de salida, así que repetirlo lee siempre la base y no su propia
  salida.
- Escribe en `<salida>.partial` y lo renombra. Solo sustituye una carpeta que ya sea un paquete `remaster` con el id
  de la receta; cualquier otra se rechaza sin tocarla.
- Si no hay ninguna imagen que agrandar no escribe nada.

**Las recetas incluidas.** `packages/content/enhance/ui_original.recipe.yaml` va dentro de `dwx` al compilarlo
(`src/bundled_recipes.hpp.in`) y `dwx extract` la ejecuta al terminar el paquete base, también para la caché de
desarrollo. Escribe `ui_original` junto al paquete base y se salta las imágenes que el disco no traiga. Cambiar la
receta cambia la salida de `dwx extract`: sube `ExtractorVersion` en el mismo commit (el disco sintético trae una
imagen de la receta, `ETCDAT/SYSTEM_W.TIM` inventada, para que la huella lo vea). La versión 2 es la primera que
escribe `ui_original`.

### Trabajo futuro

Cada arranque calcula el SHA-1 de la imagen entera, también cuando la entrada ya existe (unos 12 s para 380 MB en la
build `ci`, de depuración con ASan). Si llega a molestar, un camino rápido sería recordar el tamaño y la fecha de
modificación de la imagen junto al SHA-1 y solo volver a calcularlo cuando cambien.

## `dwx export-images`

```sh
dwx export-images <carpeta de contenido> [--with <carpeta de paquetes>]... [--language <código>] -o <carpeta>
```

Escribe las imágenes que se pueden cambiar con las [imágenes personalizadas](../../guides/custom-images.md),
con los nombres que espera el juego. El lanzador la usa para preparar su sección Imágenes.

- Monta los paquetes del contenido y de cada `--with` (por ejemplo los del equipo, para los nombres traducidos).
- `map/<id>/background_<variante>.png`: los bytes del PNG de la base, tal cual.
- `texture/.../<imagen>_palette<N>.png`: cada imagen de `texture/` en RGBA, una vez por paleta de su `_meta`; sin
  paletas, solo `_palette0`. Las páginas `texture8/` y `texture4/` no se escriben.
- `maps.tsv`: `<id>\t<nombre>` por mapa, con `map_names.NNNN` de `text/<código>/main` (por defecto `en`) o el nombre
  de la tabla si no hay traducción.
- Escribe en `<salida>.partial` y lo renombra. Solo sustituye una carpeta vacía o una exportación anterior (la que
  tiene `maps.tsv`).

Los tests: `tests/export_images_tests.cpp`, con un contenido sintético.

## `dwx script-warps`

```sh
dwx script-warps <carpeta de contenido> [--with <carpeta de paquetes>]... [--rules <id>] [-o <archivo>] [--spawns <archivo>]
```

Vuelve a sacar `field/script_warps` del Lua de la historia de los paquetes (`story/<n>.lua` y su mapa de líneas, con
los parches `story/patches/*.lua` aplicados como en el juego), para
que los cambios de mapa que un mod mueve en el Lua lleguen al campo. Detalles en
[warps de script](../../architecture/script-warps.md#desde-el-lua).

- Monta los paquetes del contenido y de cada `--with`. Los destinos del transporte vienen de
  `rules/<id>/bird_transport` (por defecto `original`, del paquete del equipo: `--with packages/content/packs/game`).
- Sin `-o` ni `--spawns` compara con el `field/script_warps` de los paquetes y, si lo tienen, con su
  `field/npc_spawns`: código 0 si coinciden, 1 si no (dice la primera línea distinta). Con `-o` escribe ahí
  `field/script_warps`, y con `--spawns` los NPC que colocan las cabeceras de mapa (`field/npc_spawns`, que el
  cooperativo lee para mostrarlos al momento), creando la carpeta si falta.
- Falla (código 2, sin escribir) si un módulo no se lee, con el módulo y la línea, o si un parche usa `original` de una
  forma que el recorrido no sigue, con el fichero del parche y su línea. Las notas dicen qué módulos no usan
  su mapa de líneas (sus registros salen sin `offset`), qué mapas no se leen y si falta el ruleset del transporte.

Los tests: `tests/script_warps_command_tests.cpp`, con un contenido sintético (con el parche de un mod a una cabecera
de mapa), y uno con `DWE_CONTENT` que comprueba que los dos documentos del paquete base salen byte a byte y que los
parches del paquete del juego se siguen.

## `dwx validate` y las carpetas de especies de un paquete

`dwx validate` monta las carpetas `species/<autor>.<nombre>/` de los paquetes que revisa como el juego monta las de
un mod (`species::SpeciesPacks`), así que un mapa, un parche o una tabla que nombra una de sus especies
(`"sample:pebblemon"`) encuentra su modelo. Solo se montan cuando la pila tiene los paquetes `base` y `game` sobre los
que se construyen (con el contenido del jugador, con `--with`); sin ellos las referencias siguen desconocidas. Sus
archivos se revisan como carpetas de especies, no otra vez como documentos del paquete. La
prueba es `tests/ValidateSpeciesFoldersTests.cpp`.

## Auditoría de alcance de `dwx validate`

Sobre la colisión tal como la carga el campo (parches del mapa y luego `field/collision_fixes`), `dwx validate` recorre
el cuerpo del jugador (su radio de `field/rules`) por una retícula de 10 unidades con el mismo test de paso del campo,
desde cada llegada a la que algo lleva. Avisa de celdas trampa (libres, junto a una pared, nunca recorridas, con un
punto del que el cuerpo no puede salir), de llegadas bloqueadas, dentro del cuadrado de un NPC que habla al tocarlo,
sin poder dar un paso o sin alcanzar ninguna salida, y de salidas cuyo disparador ningún recorrido alcanza
(`apps/dwx/src/map_reach.cpp`, `map_reach_tests`). La idea viene del comprobador de alcance de dw1horizon (MIT). Los
hallazgos que dwe no puede arreglar se permiten en `map_reach.cpp` con su razón: hoy solo las llegadas 3 a 5 de
twna01, a las que ninguna puerta lleva mientras sus warps están activos.

Un punto está muerto cuando ninguno de los pasos más largos del campo (correr, 50 unidades por cuadro) en 32
direcciones está libre. Un paso cuenta desde el borde delantero del cuerpo, como lo prueba el comprobador de
dw1horizon, así que una celda junto a una pared que el borde toca cuenta como recorrida. El disparador de una salida
solo salta cuando el recorrido lo pisa viniendo de otro valor, así que un punto donde empieza el recorrido no es una salida.
Un mapa al que solo entra el teletransporte de un script empieza desde los puntos de aparición de sus warps. Para las
llegadas solo cuentan los NPC que hablan al tocarlos (`autotalk` de `field/npc_spawns`): el campo deja salir a un cuerpo
de un cuadrado en el que empieza. Una sección que corre al llegar coloca ella misma al jugador, así que su warp no es una
llegada.

## `dwx evolution-guide`

```sh
dwx evolution-guide <carpeta de contenido> <archivo nuevo.md> [--language <en|es>]
```

Escribe en Markdown los requisitos de evolución de cada especie, desde las tablas de evolución y de especies del
contenido extraído del jugador, para la guía [cómo funcionan las evoluciones](../../guides/evolutions.md#tabla-por-especie-en-tu-equipo).
Esas tablas no se publican ([política legal](../../legal/assets.md)): el archivo es solo para el jugador.

- Una sección por nivel (bebé a campeón; los definitivos no evolucionan) y una tabla por especie, con una fila por
  destino de su carta y los cuatro grupos de la puntuación: errores de cuidado («0-N» como máximo con la marca 0x10,
  «N+» si no), peso (± 5), stats (HP y MP multiplicados por 10, porque la tabla los guarda en décimas; en un destino de
  novato, los stats favoritos) y extra. Un destino sin errores ni peso sale como «Evolución especial»; el de un bebé,
  «Siempre», como en el panel del juego.
- Lee las tablas tal como las compone el contenido, sin ruleset: son los requisitos del original.
- `--language` elige el texto de la guía: `en` (por defecto) o `es`, con las palabras del propio juego en cada una.
  Otro código es un error.
- No sustituye un archivo que ya existe.

Los tests: `tests/evolution_guide_tests.cpp`, con una tabla sintética.
