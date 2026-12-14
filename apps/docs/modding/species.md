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
  model.glb                # required (none in an egg): the model (binary glTF)
  contract.yaml            # required (none in an egg): the skeleton and animations the model has
  text/en.yaml             # required: the name in English
  text/<lang>.yaml         # optional: de, es, fr, ja, ko, pt, ru, zh
  evolution.yaml           # optional (required in an egg): the edges from and to other species
  chart.yaml               # optional: where it sits on the evolution chart
  icon.png                 # optional: the chart icon, 32x16 (normal and lit, 16x16 each)
  sounds/*.ogg             # optional: its own sounds (below)
  egg.png                  # optional, only in an egg: its shell, 128x64 (see the egg skin)
```

Only `.yaml`, `.glb`, `.png` and `.ogg` files are read; a folder holds at most 256 files and 64 MB. The textures in
`model.glb` are PNG, at most 2048 × 2048 each: the launcher refuses a larger one when it installs the zip, and the
game leaves the species out with the reason in the load report. Up to 512 × 512 the game doubles a texture with its
upscaler, like the original's; a larger one is drawn as it is, filtered with mipmaps. 1024 × 1024 is plenty for a
partner.

- **Ids.** `author.name`, each part lowercase letters, digits and `_`. In game the species is `author:name`, the
  same content id a pack gives what it adds ([packs and ids](packs.md)).
- **`species.yaml`.** `format: 1`, `id`, `level` (0 to 6: 0 is an egg, 1 a baby, 3 a rookie, 6 a mega; see
  [levels](#levels)) and optionally `type`, `size`, `stats`, `care`, `moves` (at most 16), `requires` (other species it
  needs), `chibi: false` (keeps its model out of the chibi style, see
  [the guide](new-species.md#2-the-data-speciesyaml)), `sounds` (see [sounds](#sounds)), `specialties` and
  `finisher` (see [specialties and finisher](#specialties-and-finisher)) and, in an egg, `shell`.
- **`text/<lang>.yaml`.** `name`, `description` and `finisher` (its finisher's name). A language without a file shows
  the English text.
- **`evolution.yaml`.** `from:` and `to:` lists of `{species, requires, priority}`. `requires` takes `stats`,
  `care_mistakes: {max}`, `weight`, `discipline`, `happiness`, `battles: {min | max}` and `techniques`. When two
  species declare the same edge differently, the one that loads later wins and the load report says so.
- **`chart.yaml`.** `near: <species>`: the cell goes to the free place of its level's box nearest to that species.

## Levels

The base game has five levels, like the original, and its eggs are level 0 (see [eggs](#eggs)). An installed species
may also be a **Mega**, level 6, so a line can go rookie → champion → ultimate → mega. No base species is a Mega: a disc species stops at 5, and the original plays
as before.

| Level | Name | Checks from (counter hours) | Evolves into |
|---|---|---|---|
| 0 | Egg | never: it hatches when the partner is reborn | its baby |
| 1 | Fresh | 6 | its in-training |
| 2 | In-Training | 24 | a rookie |
| 3 | Rookie | 72 | a champion |
| 4 | Champion | 144 | an ultimate |
| 5 | Ultimate | 120, only when one of its edges leads to a Mega | a Mega |
| 6 | Mega | never: it is the last step | — |

How a Mega works (rules in `rules/original/evolution.yaml`, `mega`; design in
[ADR 0029](../adr/0029-mega-level-for-community-species.md)):

- **Reaching it.** Only through edges: an `evolution.yaml` edge into the Mega, usually `from:` an ultimate, with its
  `requires`. An ultimate whose edges lead to a Mega checks again at 120 hours of its counter and picks like a
  champion (the best stat average among the targets that pass); an ultimate without one never checks, as in the
  original. An edge from another level works as any edge of that level.
- **On evolving.** The counter starts again, the partner gains 72 hours of life (instead of an ultimate's 96) and the
  player level goes up. With the hidden content's Mega step on, its numbers are used instead (the same ones).
- **Rules by level.** Where a rule has a value per level and the original stops at ultimate, a Mega takes the
  ultimate's: the training gains factor, the tournament win chances, the stand-in rows of a species with no stats of
  its own. A Mega is a grown-up for sleep and care, and refuses the items of a lower level.
- **On the chart** it goes to the Mega box, right of the Ultimate one, and its stage is shown as "Mega" (each
  language's name for it).
- **Saves and co-op.** A save keeps the partner's species id, nothing more, so old saves load as they were and a
  removed Mega falls back like any species (see below). The co-op catalog hash covers it like any species file.
- **Launcher.** The Species tab shows the level with its name: "Level 6 · Mega".

## Eggs

An egg is a species of level 0. The partner hatches from one when it is reborn: the egg box after a death offers every
egg, and a random one is taken when the partner has no lives left. A new game starts with the ruleset's partner, not
with an egg.

- **`evolution.yaml`** has exactly one `to:` edge, the baby it hatches into, with no `requires`, and no `from:`. The baby
  must be a level 1 species.
- **`stats`** in `species.yaml` are the stats the baby hatches with (a part of a partner that died of old age is added,
  as in the base game). An egg has no `care` of its own: it is never the partner.
- **The look.** Every egg is the same egg: the base game's egg mesh, which breaks into six pieces when it hatches. An
  egg has no `model.glb` or `contract.yaml`; it brings only the paint of its shell, `egg.png`, and the game lays it on
  that mesh in the egg box, in the rebirth scene and on the pieces. Without `egg.png` it looks like one of the base
  game's four eggs: `shell: 0` to `3` (0 when left out). The box draws the icon of a painted egg from the egg itself, as
  the base eggs' icons look, so `icon.png` is only its chart icon.

The base game's four eggs are species too: `game:egg_1` to `game:egg_4`, in the game pack, with the original's order,
babies and stats and no model. The box lists them first and then the installed eggs, in load order. An egg whose baby is
not installed, or is no baby, is left out (`disabled`); an egg is never saved, so removing one breaks nothing. The box
holds eight eggs, in two rows of four in the original look: an installed egg past the eighth is left out too.

### The egg skin

The base eggs paint the one mesh from a small shared texture, each with its own pattern and colours. An `egg.png` gets a
layout of its own instead, so every pixel has one place on the shell: a 128x64 PNG wrapped round the egg like a world
map round a globe.

- **Columns** go once round the egg. The middle column (64) is its front; columns 32 and 96 are its left and right
  sides, seen from the front; the left and right edges meet at its back, so paint them to match.
- **Rows** go from the top tip (row 0) through the widest part (row 32) to the bottom tip (row 63): the first and last
  rows are squeezed into the tips, as a map's poles are.
- The egg box shows the front half, columns 32 to 95. Transparent pixels are holes in the shell.

![Egg skin template](egg-skin-template.png)

The template above is 128x64, ready to paint over: red is the back, where the edges meet; blue the sides; green the
front; the yellow area is what the egg box shows, and the grey lines mark the quarter rows.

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

## Sounds

A species can bring its own voice and body sounds, as Ogg Opus files in its folder. `sounds` in `species.yaml` names a
file for any of the keys below, and `like` a base species whose sounds play where it has none of its own:

```yaml
sounds:
  like: piyo                 # optional: a base species by its bare id
  happy: sounds/happy.ogg
  step: sounds/step.ogg
```

A sound plays when one of the species' clips marks it on a tick, in the animation's glTF `extras`, next to the clip's
other extras:

```json
{ "name": "anim_02",
  "extras": { "id": 2, "ticksPerSecond": 20, "tickCount": 16, "frameCount": 16, "endsInLoop": true,
              "loops": [{ "firstTick": 0, "lastTick": 15, "count": 255 }],
              "sounds": [{ "tick": 3, "sound": "step" }, { "tick": 11, "sound": "step" }] } }
```

A tick is a frame of the clip (one key per tick). The original's own banks are still reached by number,
`{ "tick": 3, "bank": 1, "sound": 12 }`, as the base species' clips do. A clip the species does not have (happy,
scolded...) is played by a copy of the nearest one it has ([the clip list](new-species.md#3-the-model-modelglb)), with
that clip's marks plus, on its first tick, the sounds the table below gives the missing clip that the copy does not
play yet: a copy standing in for the happy gesture still says `happy`.

| Key | Bank | The original plays it on | Value |
|---|---|---|---|
| `sleep` | voice | lying down to sleep (clip 9), sleepy (17) | 48 |
| `happy` | voice | happy (5), cheering (11), the victory pose (42) | 49 |
| `scolded` | voice | being scolded (12), unhappy (7) | 50 |
| `refuse` | voice | refusing (13) | 51 |
| `complain` | voice | hungry (15), needing the toilet (16), crouching to poop (10), unhappy (7) | 52 |
| `cry` | body | the victory pose (42), cheering (11) | 53 |
| `charge` | body | a move's wind-up, falling in battle (43) | 54 |
| `attack` | body | a move's strike, a hit taken (40) | 55 |
| `step` | shared | walking and running (2, 3, 4, 35, 36) | 96 |
| `eat` | shared | eating (8) | 97 |
| `hit` | shared | a hit taken (40, 41) | 98 |
| `fall` | shared | falling (43) | 99 |
| `poop` | shared | crouching to poop (10) | 100 |

The voice is the partner's voice slot (3) and the body sounds the entity's own species slot (4: the partner's, an
enemy's in battle, a co-op ally's). A shared sound is the same for every base species, picked from the game's common
bank. What plays, in order:

1. the species' own file for that key;
2. the sound of the species it is `like`, from that species' voice or body bank;
3. the generic one: for a voice, the voice bank the original gives every species it has none for; for a body sound,
   the body bank of that same species; for a shared sound, the common bank's (a step plays `bank: 1, sound: 16`).

So a species never goes silent where the original makes a sound. The base species keep their banks as they are.

**Limits.** Ogg Opus, mono or stereo, at most 1 MB and 10 seconds per file, recorded at 8 to 48 kHz (the rate in its
Opus header; it plays at its own pitch). File names use `a-z`, `0-9`, `_` and `/`. Any encoder that writes Ogg Opus
works, for example `ffmpeg -i happy.wav -c:a libopus -b:a 48k sounds/happy.ogg`. The sounds must be your own work.

The launcher refuses a zip whose `sounds` breaks these rules (`sounds.<key>:missing`, `not-ogg`, `bad-name`,
`not-opus`, `too-big`, `too-long`, `bad-rate`, `unknown`). A folder installed by hand still loads: the game leaves the
bad sound out, plays the next one in the list and notes it in the load report (`species_sound`). An unknown key in
`sounds`, or a `like` that is no bare id, is a mistake in `species.yaml`: the species is left out.

The engine turns the files into a sound bank, `digimon/<author>/<name>/bank_meta`, played through the same slots as the
original's banks ([audio](../architecture/audio.md#64-effects-in-detail)).

## Specialties and finisher

`specialties:` lists one to three specialties (0 fire, 1 battle, 2 air, 3 earth, 4 ice, 5 mech, 6 filth, or one a
ruleset adds from 7 on); the first is the one it learns techniques from on evolving. Without it the species has fire
(0), as before.

`finisher:` gives the species its own finisher. Its pack adds the move `<author>:<name>_finisher` after the species'
`moves` (they count toward the 16) and names it with `finisher:` in `text/<lang>.yaml` (English's, else the species'
name, in a language that leaves it out):

```yaml
finisher:
  power: 240               # or one per level, { 4: 240, 5: 360 }, so a line can share the block
  effect: blaze_blast      # the move whose effect it plays; its own effect/<id>/ when left out
  special: 3               # its specialty; the species' first when left out
  area: false              # true hits every enemy in range
  dodgeable: false         # true rolls its hit like a technique's; a finisher always hits otherwise
```

`accuracy`, `status`, `status_chance`, `distance`, `iframes` and `mp_cost` are optional too and default to the base
finishers' most common numbers (100, 0, 0, 360000, 1, 40). The finisher goes in the finisher slot when the partner
evolves into the species, as a base finisher does ([battle](../modules/game/battle.md#pack-finishers)). An egg has
none.

## Installing

The launcher's **Species** tab installs a zip (the folder at its root, or the folder itself), turns species on and
off, orders them and removes them. It keeps them in `<data>/species/<id>/` with a `load_order.yaml`, and starts the
game with `--species <data>/species`. The game can also be started by hand with `--species <folder>`.
`dwx validate` reads the `species/<id>/` folders a pack brings the same way and says why the game would leave each one
out ([dwx validate](../architecture/assets-pipeline.md#dwx-validate)).

## When something is missing

Every species is optional and can be removed without breaking a save (plan D11). At start the game writes the load
report (`--load-report`, the launcher's `<data>/load_report.yaml`), which the launcher's tab shows; every kind of
reference and its plan B is in [Optional content](../architecture/optional-content.md):

| Missing | What the game does | Note kind |
|---|---|---|
| A folder that does not read, or a species it `requires` | The species is left out | `disabled` |
| An egg's baby | The egg is left out of the egg box | `disabled` |
| One end of an edge | The edge is left out | `pruned` |
| The same edge declared twice, differently | The later one wins | `conflict` |
| A saved partner's species | The partner plays as the last installed form of its line, and the save keeps the species for when it comes back | `fallback` |
| A sound file, or the species it is `like` | The next sound in the list plays: the borrowed one, then the generic one | `fallback` |
| The icon | The cell borrows the icon of the species it is near | — |

A raised form of a removed species stays in the save as it is and counts again once the species is back.
