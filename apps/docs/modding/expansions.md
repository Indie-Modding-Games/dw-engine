# Expansions

An expansion is one content pack of the `mods` layer that the player installs from a zip in the launcher and turns on
when they want it: new maps, story, tables, models, sounds and species, all in one folder. The game mounts it with
`--mods` like any other mod ([packs and ids](packs.md)), so everything a pack can do, an expansion can do. Expansions
are opt-in: an installed one stays off until the player turns it on.

An expansion brings only its own work, like any mod ([asset policy](../legal/assets.md)).

## The folder

```text
voyage/                      # the folder's name is the pack id
  pack.yaml                  # required: id, version, layer: mods
  license.txt                # optional: named by pack.yaml's license
  data/*.yaml                # new table entries (<pack>:<name> ids)
  map/voyage/<name>/         # new maps (add a new map)
  text/<lang>/voyage.yaml    # its texts
  ...                        # any other asset of a pack
  species/                   # optional: community species folders
    sample.pebble/           # one species folder, exactly as the launcher installs it
```

The zip holds that folder (or its files at the zip's root). Every file outside `species/` is an asset, so its name
must give an asset id: lowercase letters, digits and `_` in the folders, `<name>.<extension>` with one dot
([asset ids](packs.md#asset-ids)). A file named `LICENSE` or `README.md` does not mount: name it `license.txt` or
`readme.md`.

## pack.yaml

```yaml
id: voyage
version: 1.0.0
layer: mods
api: "1.x"
expansion: true
name: { en: "Voyage", es: "Viaje" }
description: { en: "New maps to visit.", es: "Mapas nuevos para visitar." }
credits: "Made by the voyage team"
license: license.txt
dependencies:
  - id: game
    min_version: 0.1.0
```

`id`, `version` and `layer: mods` are required. The launcher shows `name` and `description` in its language (else
English), the version, `credits` and the first line of the `license` file. `api` is required as soon as the pack
brings Lua scripts, as in every mod. `expansion: true` marks the pack as one that adds to the adventure
([saved games](#saved-games)).

## Species inside

A `species/` folder at the pack's root holds species folders in [the species format](species.md#the-folder). The game
reads them like the launcher's species folder: the same checks, one generated pack per author and the same notes in
the load report. Their packs need the expansion, so they mount only while it is mounted; if the expansion is left out
(another API, a broken file), its species are left out too. Without a `load_order.yaml` in `species/` every folder
loads, by name.

The player's own species load first: a species id that is installed in `<data>/species/` and also ships in an
expansion loads once, from the player's folder, and the expansion's copy is listed in the load report. An author whose
species come from an expansion gets one pack for all of them, so that pack needs the expansion even for the author's
species installed on their own. Only expansions that are folders read their `species/`; a `.pak` archive does not.

## Installing and turning on

The launcher's Expansions section installs a zip (pick it or drop it): the pack is unpacked into
`<data>/expansions/<id>/`, replacing an older one with the same id. It refuses a zip over 1 GB or 20000 files, a path
that leaves the folder, a file type the game does not load (only `.yaml`, `.json`, `.lua`, `.glb`, `.png`, `.ogg`,
`.wav`, `.mid`, `.sf2`, `.rml`, `.rcss`, `.ttf`, `.otf`, `.txt` and `.md`), a file whose name gives no asset id, a
`pack.yaml` that is not of the `mods` layer and a `license` that is not in the pack.

The expansions that are on are listed in `<data>/expansions/load_order.yaml`:

```yaml
format: 1
enabled:
- voyage
- islands
```

Without the file, none is on. "Play" adds one `--mods <data>/expansions/<id>` per expansion that is on, in this order.
The order decides which expansion's species load first; the stack itself follows each pack's `layer` and `priority`
([packs and ids](packs.md)).

## On the world map

`world_map/chart.yaml` puts the expansion's places on the world map (M): its areas, places, roads and maps, a picture
over the island's ground, or a land across the sea. The map joins it with the game's own and shows it only while the
expansion plays; the island's file never changes ([the chart file](../modules/game/world_chart.md#a-pack-adds-to-the-map)).
The names go in `localization/<lang>/`.

```yaml
zones:
  - {id: voyage_cove, name: voyage_map.cove, about: voyage_map.cove_about, main: cove_pier, at: [20, 88]}
places:
  - {id: cove_pier, zone: voyage_cove, at: [20, 88], name: voyage_map.pier, services: [boat, save]}
maps:
  "voyage:pier": {place: cove_pier, at: [20, 88]}
```

## Saved games

A game saved on a map that an expansion adds does not load without that expansion: turn it on again (or install it
again) to load that save ([add a new map](new-maps.md#4-check-it-and-play-it)). Removing an expansion asks first.

With `--save-packs` (off by default) a loaded game sees only the expansions it was saved with: the ones it does not
list leave, with every pack that depends on them, and nothing of theirs reaches it. An expansion that a pack of the
save needs stays. Packs without `expansion: true` are never left out, so new species and looks show in every saved
game.
