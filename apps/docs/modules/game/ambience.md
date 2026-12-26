# ambience

The nature sound of the field's maps (`dwe::game::ambience`, `game` layer): the forest, the leaves, the water, the
crickets and the animals, by the hour, the weather and where the player is. **Engine addition**: the original has none.
It only sounds: no rule, saved value, trace or network message reads it, its clock is the frames' seconds and its random
numbers are its own, so in co-op each player hears their own.

The module plays nothing. `AmbienceDirector` answers, for each frame, which loops sound with which volume and side and
which calls start; `NatureAmbience` (`apps/game/src/ambience`) turns that into voices on the `Nature` bus of
[audio](../../architecture/audio.md), whose volume is the option "Nature volume" ([game](../apps/game.md)). `ClipLoader`
reads and decodes the sounds on a thread of its own when they are first needed and lets go of them six seconds after the
last use. At volume 0 nothing is read, loaded or played.

## What sounds

- **Bed**: one loop for the whole map, another at dusk and at night and another in the rain. It moves to the next map's
  in 1.5 s, and a bed two maps share goes on as the same voice, without a cut. The hour changes over 20 s; entering a map
  starts at the hour it is.
- **Sources**: loops born at a point or along a line. The volume falls softly from the place to `radius` and the side
  follows the place's position. The three loudest where the player stands sound at once; one that gives way fades out
  before the next fades in, and it keeps its turn against one hardly louder.
- **Waves**: on a [layered map](../../formats/map-layers.md) that draws its shore, each wave has a sound of its
  size that starts early enough to break on the sand when the picture's wave does, from the shore nearest to the player.
  The loop of the shore (`shore_waves`) is silent there, and comes back if the player stops the map's movement.
- **Animals**: single calls, near or far, from any side, with 8 to 26 s of silence between them. A source can also be an
  animal, which then calls from its place. Each one keeps its hours; rain and heavy snow silence them and bring the ones
  of `weather: wet`, and a storm silences them all.
- **Wind** raises the leaves (`wind` of each sound).
- **Scene**: half the volume while someone speaks, a menu is open or the game is paused; almost nothing in a battle;
  silence during an evolution, a death or a night's sleep. No animal starts outside the open field.

Rain, wind gusts and thunder themselves are the [weather](weather.md)'s and stay on the effects volume.

## The catalog: `field/ambience.yaml`

Schema `field_ambience.schema.json`. Each pack may have one: its names are added to those of the packs below, a name it
repeats is replaced, and its `regions` are looked at first.

| Key | What it has |
|---|---|
| `sounds` | A name for each loop: `file` (without extension), `gain` (0 to 1), `wind` (what multiplies the gain in full wind). `shore_waves: true` is a loop that a map which draws its own waves does not need. With `animal` instead of `file`, an animal that calls from the place |
| `aliases` | Other names for the same sounds, `alias: name` |
| `beds` | `day`, `dusk` and `night` (a missing one is the day's), `rain`, and the `animals` and `rain_animals` of the maps that name none |
| `animals` | `calls` (files), `hours` (`day`, `dusk`, `night`), `weather` (`fair` or `wet`), `gain` |
| `waves` | The sounds of the drawn waves, from the smallest: `from` (the least strength, 1 is the greatest of a sea and a lake's are under 0.2), `calls`, `to_sand` (seconds from the start of the sound to the sand) and `gain`. A pack's list replaces the one below |
| `regions` | The `bed` and `animals` of the maps without a file of their own: `maps` are ids or prefixes that end in `*` |
| `mix` | Times, shares and limits of all the above |

## One map: `map/<id>/ambience.yaml`

Schema `map_ambience.schema.json`. The top pack's file is the map's, whole; what it leaves out comes from its region.

```yaml
map: fall_08
picture: [896, 640]
ambience:
  bed: leaves
  sources:
    - { sound: waterfall, line: [[380, 265], [520, 265], [650, 265]], radius: 600 }
    - { sound: campfire, at: [210, 480], radius: 260, hours: [dusk, night] }
  animals: [tit, robin]
```

- Pixels are those of a picture of the size `picture`, whatever size the map's own background has: the game converts
  the player's position to it. Zoom, widescreen and the window's size do not change what is heard.
- `bed: none` is a map without a bed, and `animals: []` one without animals.
- `at` is a point and `line` two to eight points: the sound comes from the nearest one of the line.
- `object: 7` is a source that sounds only while sprite 7 of the map's objects is shown, and `unless: 7` one that sounds
  only while it is not: a fountain the story turns on, a waterfall it stops. The number and the state are those of the
  same keys of a [piece of the map's layers](../../formats/map-layers.md); a source has one key or the other. The sound
  comes and goes in half a second, and on entering the map only what the story leaves on starts.
- `shore` names the map whose coast the waves break on.

A map without a file and without a region is silent, which is how interiors stay.

## The original's maps

The game pack gives the original's outdoor maps a bed by region (`regions` of its `field/ambience.yaml`) and a file to
the 49 with water in their picture. Where the song already has birds and insects (`mayo`, `trop`, `miha` and `trai00`)
there is no bed and no animal, only water. The option "Island sounds" (`island_nature`, on by default) turns all of it
off: those maps then sound as the original's, and only the maps of a pack, whose ids carry its name, keep their nature. It is a row of the [classic or retail](../../architecture/game-variants.md) group, and the
Classic mode keeps it off.

`dwx validate` checks every pack: names that no catalog has, sounds without a file, a sprite the map does not have, a map that does not exist, and a
`picture` with another shape than the map's background. In the game a bad file is a warning and the map stays with its
region's sound.

## Sounds {#level}

Ogg Opus at 48 kHz. A loop has `LOOPSTART` and `LOOPLENGTH`; without them it starts again when it ends. The game's own
are measured at -23 LUFS, so `gain` alone sets the level; a pack's should be near that. They live in `sound/nature/`,
all of them synthesized for the engine. The mixer lifts the nature by 6 dB at the full volume, and the option starts
at 7 of 10: a bed sounds some 14 dB under the songs and a waterfall beside the player some 9.

## See it work

`--audio-capture <file.wav>` ([command line](../../guides/vertical-slice.md)) writes the game's mix to a file instead of
the sound device, and the log gets a line `[ambience]` every half second with the player's place on the picture, the
hour, the volume and side of each loop, how many calls are sounding and the clock of the drawn waves.

## Tests

`packages/game/ambience/tests` (beds, sources, waves, animals), `packages/engine/assets/tests/AmbienceTests.cpp` (documents and
checks) and `apps/game/tests/NatureAmbienceTests.cpp` (voices, loading, volume at zero).
