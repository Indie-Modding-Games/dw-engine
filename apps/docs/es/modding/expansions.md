# Expansiones

Una expansión es un paquete de contenido de la capa `mods` que el jugador instala desde un zip en el launcher y activa
cuando quiere: mapas nuevos, historia, tablas, modelos, sonidos y especies, todo en una carpeta. El juego la monta con
`--mods` como cualquier otro mod ([paquetes e ids](packs.md)), así que todo lo que puede hacer un paquete lo puede
hacer una expansión. Las expansiones son opcionales: una instalada sigue desactivada hasta que el jugador la activa.

Una expansión trae solo su propio trabajo, como cualquier mod ([política de assets](../legal/assets.md)).

## La carpeta

```text
voyage/                      # el nombre de la carpeta es el id del paquete
  pack.yaml                  # obligatorio: id, version, layer: mods
  license.txt                # opcional: lo nombra el license de pack.yaml
  data/*.yaml                # entradas nuevas de tablas (ids <paquete>:<nombre>)
  map/voyage/<nombre>/       # mapas nuevos (añadir un mapa)
  text/<idioma>/voyage.yaml  # sus textos
  ...                        # cualquier otro asset de un paquete
  species/                   # opcional: carpetas de especies de la comunidad
    sample.pebble/           # una carpeta de especie, igual que la instala el launcher
```

El zip lleva esa carpeta (o sus archivos en la raíz del zip). Todo archivo fuera de `species/` es un asset, así que su
nombre tiene que dar un id de asset: letras minúsculas, dígitos y `_` en las carpetas, `<nombre>.<extensión>` con un
solo punto ([ids de asset](packs.md#ids-de-asset)). Un archivo llamado `LICENSE` o `README.md` no se monta: llámalo
`license.txt` o `readme.md`.

## pack.yaml

```yaml
id: voyage
version: 1.0.0
layer: mods
api: "1.x"
expansion: true
name: { en: "Voyage", es: "Viaje" }
description: { en: "New maps to visit.", es: "Mapas nuevos para visitar." }
credits: "Hecho por el equipo de voyage"
license: license.txt
dependencies:
  - id: game
    min_version: 0.1.0
```

`id`, `version` y `layer: mods` son obligatorios. El launcher muestra `name` y `description` en su idioma (si no, en
inglés), la versión, `credits` y la primera línea del archivo de `license`. `api` es obligatorio en cuanto el paquete
trae scripts Lua, como en todo mod. `expansion: true` marca el paquete como uno que añade a la aventura
([partidas guardadas](#partidas-guardadas)).

## Especies dentro

Una carpeta `species/` en la raíz del paquete tiene carpetas de especie en [el formato de especie](species.md#la-carpeta).
El juego las lee como la carpeta de especies del launcher: las mismas comprobaciones, un paquete generado por autor y
las mismas notas en el informe de carga. Sus paquetes necesitan la expansión, así que solo se montan mientras ella está
montada; si la expansión queda fuera (otra API, un archivo roto), sus especies también. Sin un `load_order.yaml` en
`species/` se cargan todas las carpetas, por nombre.

Las especies propias del jugador se cargan primero: un id de especie instalado en `<data>/species/` que también viene en
una expansión se carga una vez, desde la carpeta del jugador, y la copia de la expansión aparece en el informe de carga.
Un autor cuyas especies vienen en una expansión tiene un solo paquete para todas, así que ese paquete necesita la
expansión también para las especies de ese autor instaladas por separado. Solo las expansiones que son carpetas leen su
`species/`; un archivo `.pak` no.

## Instalar y activar

La sección Expansiones del launcher instala un zip (elígelo o suéltalo): el paquete se desempaqueta en
`<data>/expansions/<id>/` y reemplaza uno anterior con el mismo id. Rechaza un zip de más de 1 GB o 20000 archivos, una
ruta que sale de la carpeta, un tipo de archivo que el juego no carga (solo `.yaml`, `.json`, `.lua`, `.glb`, `.png`,
`.ogg`, `.wav`, `.mid`, `.sf2`, `.rml`, `.rcss`, `.ttf`, `.otf`, `.txt` y `.md`), un archivo cuyo nombre no da un id de
asset, un `pack.yaml` que no es de la capa `mods` y un `license` que no está en el paquete.

Las expansiones activadas están en `<data>/expansions/load_order.yaml`:

```yaml
format: 1
enabled:
- voyage
- islands
```

Sin el archivo no hay ninguna activada. "Jugar" añade un `--mods <data>/expansions/<id>` por cada expansión activada,
en este orden. El orden decide de qué expansión se cargan antes las especies; la pila en sí sigue la `layer` y la
`priority` de cada paquete ([paquetes e ids](packs.md)).

## En el mapa del mundo

`world_map/chart.yaml` pone los sitios de la expansión en el mapa del mundo (M): sus zonas, sitios, caminos y mapas, una
imagen sobre el suelo de la isla o una tierra al otro lado del mar. El mapa lo une al del juego y lo enseña solo mientras
la expansión se juega; el archivo de la isla no cambia
([el archivo del mapa](../modules/game/world_chart.md#un-paquete-añade-al-mapa)). Los nombres van en `localization/<lang>/`.

```yaml
zones:
  - {id: voyage_cove, name: voyage_map.cove, about: voyage_map.cove_about, main: cove_pier, at: [20, 88]}
places:
  - {id: cove_pier, zone: voyage_cove, at: [20, 88], name: voyage_map.pier, services: [boat, save]}
maps:
  "voyage:pier": {place: cove_pier, at: [20, 88]}
```

## Partidas guardadas

Una partida guardada en un mapa que añade una expansión no carga sin esa expansión: actívala de nuevo (o vuelve a
instalarla) para cargar esa partida ([añadir un mapa nuevo](new-maps.md#4-comprobarlo-y-jugarlo)). Quitar una
expansión pregunta antes.

Con `--save-packs` (apagado por defecto) una partida cargada solo ve las expansiones con las que se guardó: las que no
lista salen, con todos los paquetes que dependen de ellas, y nada suyo le llega. Se queda la expansión que necesita un
paquete de la partida. Los paquetes sin `expansion: true` nunca se quedan fuera, así que las especies y los aspectos
nuevos salen en todas las partidas.
