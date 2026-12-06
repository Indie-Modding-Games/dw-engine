# Species

A species is one folder: its data, its model, its texts and its evolution edges travel together, and the launcher
installs it from a zip. The base game's species use the same folders (phase A5, below). The sample is
`packages/content/examples/species/sample.pebblemon`, a made-up champion that the base rookie can evolve into.
To make your own from zero to playing, follow [a new species, step by step](new-species.md).

A species brings only its own work. It never carries data, images or texts from the original
([asset policy](../legal/assets.md)); it may name a base species by its id (`agum`) to evolve from it.

## The folder

```text
sample.pebblemon/          # the folder's name is the species id
  species.yaml             # required: the id, level and stats
  model.glb                # required: the model (binary glTF)
  contract.yaml            # required: the skeleton and animations the model has
  text/en.yaml             # required: the name in English
  text/<lang>.yaml         # optional: de, es, fr, ja, ko, pt, ru, zh
  evolution.yaml           # optional: the edges from and to other species
  chart.yaml               # optional: where it sits on the evolution chart
  icon.png                 # optional: the chart icon, 32x16 (normal and lit, 16x16 each)
```

Only `.yaml`, `.glb`, `.png` and `.ogg` files are read; a folder holds at most 256 files and 64 MB.

- **Ids.** `author.name`, each part lowercase letters, digits and `_`. In game the species is `author:name`, the
  same content id a pack gives what it adds ([packs and ids](packs.md)).
- **`species.yaml`.** `format: 1`, `id`, `level` (1 to 5, rookie is 3) and optionally `type`, `size`, `stats`,
  `care`, `moves` (at most 16) and `requires` (other species it needs).
- **`text/<lang>.yaml`.** `name` and `description`. A language without a file shows the English text.
- **`evolution.yaml`.** `from:` and `to:` lists of `{species, requires, priority}`. `requires` takes `stats`,
  `care_mistakes: {max}`, `weight`, `discipline`, `happiness`, `battles: {min | max}` and `techniques`. When two
  species declare the same edge differently, the one that loads later wins and the load report says so.
- **`chart.yaml`.** `near: <species>`: the cell goes to the free place of its level's box nearest to that species.

## The base species

`dwx extract` writes every species of the player's disc as its own folder, `digimon/<id>/` in the base pack, with a
bare id (`agum`); nothing of the disc is in the repository. There is no table with a row per species any more.

```text
digimon/agum/
  species.yaml      # the folder format plus `original` (the disc's number, name, file and bone count) and `battle`
  evolution.yaml    # `requirement` (the disc's row) and `paths` (its from and to slots)
  chart.yaml        # `cell`: its place on the original chart
  skeleton.yaml     # `bones`
  text/en.yaml      # `name`
  model.glb, contract.yaml, texture.png, texture_meta.yaml
```

Other packs add files to a base species' folder: a translation its `text/<lang>.yaml`, the game pack its
`animations.yaml` (how its partner clips are made) and `flame.yaml` (the flame strip of the fire species).

When the engine's packs open, the folders are joined in memory into the tables the systems read (`data/digimon`,
`data/raise`, `data/evolution`, `data/evolution_chart` and the names, `species.digimon_names.<id>`), as a generated
`species` pack. The game keeps that cooked catalog in `<data>/cache/species/<hash>/`, keyed by the hash of every
species file, and reads it from there while nothing changes. The same hash goes in the co-op hello: a host refuses a
guest with another catalog.

The disc's numbers only stay where the original's data still uses them (map characters, story variables, old story
scripts). `species::OriginalIndex` is the one map between a number and an id. Story scripts name species by id:
`story.load_species_model("agum")`; a number still loads, through that index.

## Installing

The launcher's **Species** tab installs a zip (the folder at its root, or the folder itself), turns species on and
off, orders them and removes them. It keeps them in `<data>/species/<id>/` with a `load_order.yaml`, and starts the
game with `--species <data>/species`. The game can also be started by hand with `--species <folder>`.

## When something is missing

Every species is optional and can be removed without breaking a save (plan D11). At start the game writes the load
report (`--load-report`, the launcher's `<data>/load_report.yaml`), which the launcher's tab shows; every kind of
reference and its plan B is in [Optional content](../architecture/optional-content.md):

| Missing | What the game does | Note kind |
|---|---|---|
| A folder that does not read, or a species it `requires` | The species is left out | `disabled` |
| One end of an edge | The edge is left out | `pruned` |
| The same edge declared twice, differently | The later one wins | `conflict` |
| A saved partner's species | The partner plays as the last installed form of its line, and the save keeps the species for when it comes back | `fallback` |
| The icon | The cell borrows the icon of the species it is near | — |

A raised form of a removed species stays in the save as it is and counts again once the species is back.
