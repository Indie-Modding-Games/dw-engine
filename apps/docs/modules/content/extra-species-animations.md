# Extra species animations

The species that the rulesets add as a partner ([extra evolutions](../game/extra-evolutions.md) and the
[hidden content](../game/evolution.md#hidden-content)) were never raised in the original, so their models lack most of
the clips a partner plays. This page lists, for each of them, every clip the game asks a partner for and how the game
gets it now. Panjyamon, Gigadramon and MetalEtemon are not listed: the original already raises them (with an item) and
their models carry every partner clip but the rebirth (28), like 30 of the original's partner forms.

## What was missing

- **The 49 enemy and boss models** have their idle, walk, run, sulk, battle and technique clips, and none of the care,
  gym and gesture ones: eating (8), cheering when praised (11), the fright when scolded (12), refusing (13), happy and
  unhappy (5, 7), sleeping (9), the potty (10), hungry, sick, sleepy and tired (14 to 18), the gym courses (21 to 25,
  27) and the rebirth (28). The field played their idle or walk instead, or kept the clip it was showing; Myotismon
  and Machinedramon had hand stand-ins (another clip of their own for each).
- **A finisher put in an empty slot** of an enemy's row (`moves` in `all_species`) has no technique clip: the fighter
  stood still while the move went out.
- **The 11 character models** already had their partner clips made from a recipe, but four lacked the rebirth (28),
  because their donor lacks it too.

## How each gap is filled

In this order, per clip:

1. **Its own clip**, when the model has it. Enemy recipes keep all of their own (`keep: all`).
2. **Retarget** from a partner form of the original (`digimon/<id>/animations.yaml` in the game pack,
   [partner clips](../engine/animation.md#partner-clips)): the one the species copies its raising from when the skeleton
   is the same (`bones: same`), else the closest one through a bone map (trunk, head, arms, legs and tail to the donor
   bone that does the same; the bones left out, like a long tail or a cape, follow their parent).
3. **Made motion** on its own idle, timed by a donor (`mode: procedural`), for the two with no similar partner form
   (Tankmon and Otamamon).
4. **Stand-in** of the ruleset patch (`clips`, missing id → id it plays): the finisher of an empty slot plays the
   species' first technique (46), and where the donor lacks the rebirth (28), or has it as a still pose, it plays the
   cheer (11). A stand-in also replaces a clip of the species' own that holds still (Meteormon's rebirth).

No clip is left to the field's fallback (the nearest of the five clips every partner has), and none is a frozen
frame: the content test below checks it.

## Inventory

Made by `packages/tooling/extra_species_animations.py` from the user's extracted content (`--content` or `DWE_CONTENT`): run it
again after changing a recipe or a patch, and `--check` fails when the page is stale or a clip is left without one.
*Missing in its model* is what the species had before (its own model, a still pose counted as missing); *Filled* says how each of those clips is played
now, and *Left* the ones still without a clip. Technique clips are 46 and up, one per slot of the move row.

<!-- generated: packages/tooling/extra_species_animations.py -->

60 species, 1557 clips missing in their own models; 0 left without a clip.

### Clips the partner plays

| Id | Clip | Own models lacking it |
|---|---|---|
| 0 | idle | 0 |
| 1 | idle tired | 11 |
| 2 | walk | 3 |
| 3 | walk tired | 60 |
| 4 | run | 10 |
| 5 | happy | 59 |
| 7 | unhappy | 59 |
| 8 | eat | 60 |
| 9 | lie down to sleep | 60 |
| 10 | crouch (poop) | 60 |
| 11 | cheer (praise) | 59 |
| 12 | scared (scold) | 59 |
| 13 | refuse | 60 |
| 14 | hurt | 60 |
| 15 | hungry | 60 |
| 16 | needs the toilet | 60 |
| 17 | sleepy | 60 |
| 18 | tired | 60 |
| 19 | sulk | 11 |
| 21 | gym 1 | 60 |
| 22 | gym 2 | 60 |
| 23 | gym 3 | 60 |
| 24 | gym 4 | 60 |
| 25 | gym 5 (boosted scold) | 60 |
| 27 | gym work | 60 |
| 28 | reborn | 57 |
| 33 | on guard | 11 |
| 34 | on guard weak | 11 |
| 35 | walk weak | 11 |
| 36 | battle walk | 11 |
| 37 | block | 11 |
| 40 | takes a hit | 11 |
| 41 | hit from behind | 11 |
| 42 | victory pose | 11 |
| 43 | falls | 11 |
| 44 | gets up | 11 |

### Per species

| Species | Stage | Donor | How | Missing in its model | Filled | Left |
|---|---|---|---|---|---|---|
| `vand` Myotismon | Ultimate | `devi` | bone map | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; stand-in: 51→46 | 0 |
| `yanm` Yanmamon | Rookie | `kabu` | bone map | 21 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; stand-in: 28→11 | 0 |
| `gotu` Gotsumon | Rookie | `gabu` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; stand-in: 49→46 | 0 |
| `flar` Flarerizamon | Rookie | `agum` | bone map | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; stand-in: 51→46 | 0 |
| `waru` WaruMonzaemon | Ultimate | `monz` | bone map | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; stand-in: 28→11 50→46 | 0 |
| `ykag` SnowAgumon | Rookie | `gabu` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; stand-in: 51→46 | 0 |
| `hyog` Hyogamon | Champion | `ogre` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; stand-in: 28→11 52→46 | 0 |
| `pcsc` PlatinumSukamon | Champion | `scum` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; stand-in: 51→46 | 0 |
| `doku` Dokunemon | Rookie | `kune` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; stand-in: 51→46 | 0 |
| `sima` ShimaUnimon | Champion | `unim` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; stand-in: 28→11 52→46 | 0 |
| `tank` Tankmon | Champion | `andr` | made motion | 22 | made motion: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; stand-in: 50→46 | 0 |
| `redv` RedVegiemon | Champion | `vegi` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; stand-in: 52→46 | 0 |
| `jmoj` J-Mojyamon | Champion | `moja` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; stand-in: 51→46 | 0 |
| `nise` NiseDrimogemon | Champion | `dori` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; stand-in: 52→46 | 0 |
| `gobr` Goburimon | Rookie | `gabu` | bone map | 21 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28 | 0 |
| `tuti` MudFrigimon | Champion | `yuki` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; stand-in: 28→11 51→46 | 0 |
| `psyc` Psychemon | Rookie | `gabu` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; stand-in: 51→46 | 0 |
| `modo` ModokiBetamon | Rookie | `beta` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; stand-in: 28→11 51→46 | 0 |
| `toya` ToyAgumon | Rookie | `agum` | same skeleton | 21 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28 | 0 |
| `pidd` Piddomon | Champion | `ange` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; stand-in: 52→46 | 0 |
| `arur` Aruraumon | Rookie | `palm` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; stand-in: 28→11 51→46 | 0 |
| `gere` Geremon | Champion | `nume` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; stand-in: 52→46 | 0 |
| `varm` Vermilimon | Champion | `mono` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; stand-in: 54→46 | 0 |
| `fuga` Fugamon | Champion | `ogre` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; stand-in: 28→11 52→46 | 0 |
| `tkka` Tekkamon | Ultimate | `giro` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; stand-in: 50→46 | 0 |
| `mris` MoriShellmon | Champion | `shel` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; stand-in: 28→11 52→46 | 0 |
| `gard` Guardromon | Champion | `andr` | bone map | 21 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28 | 0 |
| `mcho` Muchomon | Rookie | `penm` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; stand-in: 50→46 | 0 |
| `icem` Icemon | Rookie | `gabu` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; stand-in: 49→46 | 0 |
| `akat` Akatorimon | Champion | `coca` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; stand-in: 28→11 52→46 | 0 |
| `tuka` Tsukaimon | Rookie | `pata` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; stand-in: 28→11 52→46 | 0 |
| `sham` Sharmamon | Rookie | `gabu` | bone map | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; stand-in: 51→46 | 0 |
| `clea` ClearAgumon | Rookie | `agum` | same skeleton | 21 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28 | 0 |
| `zass` Weedmon | Champion | `vegi` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; stand-in: 52→46 | 0 |
| `icdv` IceDevimon | Champion | `devi` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; stand-in: 51→46 | 0 |
| `dkrz` Darkrizamon | Rookie | `agum` | bone map | 21 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28 | 0 |
| `sndy` SandYanmamon | Rookie | `kabu` | bone map | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; stand-in: 28→11 49→46 | 0 |
| `sngb` SnowGoburimon | Rookie | `gabu` | bone map | 21 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28 | 0 |
| `blmr` BlueMeramon | Champion | `mera` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; stand-in: 28→11 54→46 | 0 |
| `grur` Gururumon | Champion | `garu` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; stand-in: 28→11 52→46 | 0 |
| `sabd` Saberdramon | Champion | `bird` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; stand-in: 52→46 | 0 |
| `soul` Soulmon | Champion | `bake` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; stand-in: 28→11 52→46 | 0 |
| `gole` Rockmon | Champion | `yuki` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; stand-in: 28→11 52→46 | 0 |
| `otam` Otamamon | Rookie | `beta` | made motion | 21 | made motion: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; stand-in: 48→46 | 0 |
| `geco` Gekomon | Champion | `agum` | bone map | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; stand-in: 50→46 | 0 |
| `tent` Tentomon | Rookie | `kabu` | bone map | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; stand-in: 28→11 51→46 | 0 |
| `wrse` WaruSeadramon | Ultimate | `mgsd` | same skeleton | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; stand-in: 28→11 50→46 | 0 |
| `inse` Meteormon | Rookie | `agum` | same skeleton | 21 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; stand-in: 28→11 | 0 |
| `muge` Machinedramon | Ultimate | `tyra` | bone map | 20 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 | 0 |
| `anlg` Analogman | — | `andr` | bone map | 48 | retarget: 1 3 4 5 7 8 9 10 11 12 13 14 15 16 17 18 19 21 22 23 24 25 27 28 33 34 35 36 37 40 41 42 43 44 46 47 48 49 50 51 52 53 54 55 56 57 58 59 60 | 0 |
| `jiji` Jijimon | — | `mtma` | bone map | 48 | retarget: 1 3 4 5 7 8 9 10 11 12 13 14 15 16 17 18 19 21 22 23 24 25 27 28 33 34 35 36 37 40 41 42 43 44 46 47 48 49 50 51 52 53 54 55 56 57 58 59 | 0 |
| `tens` Market Manager | — | `mame` | bone map | 48 | retarget: 1 3 4 5 7 8 9 10 11 12 13 14 15 16 17 18 19 21 22 23 24 25 27 28 33 34 35 36 37 40 41 42 43 44 46 47 48 49 50 51 52 53 54 55 56 57 58 59 | 0 |
| `tono` ShogunGekomon | — | `etem` | made motion | 46 | made motion: 1 2 3 4 5 7 8 9 10 11 12 13 14 15 16 17 18 19 21 22 23 24 25 27 33 34 35 36 37 40 41 42 43 44 46 47 48 49 50 51 52 53 54 55 56 57 58 59; stand-in: 28→11 | 0 |
| `scud` King of Sukamon | Champion | `scum` | same skeleton | 44 | retarget: 1 2 3 4 5 7 8 9 10 11 12 13 14 15 16 17 18 19 21 22 23 24 25 27 28 33 34 35 36 37 40 41 42 43 44 46 47 48 49 50 51 52 53 54 | 0 |
| `jure` Cherrymon | — | `vegi` | made motion | 44 | made motion: 1 2 3 4 5 7 8 9 10 11 12 13 14 15 16 17 18 19 21 22 23 24 25 27 28 33 34 35 36 37 40 41 42 43 44 46 47 48 49 50 51 52 53 54 | 0 |
| `hagu` Hagurumon | — | `elec` | made motion | 42 | made motion: 1 3 4 5 7 8 9 10 11 12 13 14 15 16 17 18 19 21 22 23 24 25 27 33 34 35 36 37 40 41 42 43 44 46 47 48 49 50 51 52 53; stand-in: 28→11 | 0 |
| `brik` Tinmon | — | `ogre` | made motion | 46 | made motion: 1 3 4 5 7 8 9 10 11 12 13 14 15 16 17 18 19 21 22 23 24 25 27 33 34 35 36 37 40 41 42 43 44 46 47 48 49 50 51 52 53 54 55 56 57; stand-in: 28→11 | 0 |
| `tirs` Master Tyrannomon | — | `tyra` | same skeleton | 44 | retarget: 1 3 4 5 7 8 9 10 11 12 13 14 15 16 17 18 19 21 22 23 24 25 27 28 33 34 35 36 37 40 41 42 43 44 46 47 48 49 50 51 52 53 54 55 56 | 0 |
| `brak` Brachiomon | — | `mono` | bone map | 46 | retarget: 1 3 4 5 7 8 9 10 11 12 13 14 15 16 17 18 19 21 22 23 24 25 27 28 33 34 35 36 37 40 41 42 43 44 46 47 48 49 50 51 52 53 54 55 56 57 | 0 |
| `puti` DemiMeramon | Fresh | `tuno` | same skeleton | 34 | retarget: 1 3 5 7 8 9 10 11 12 13 14 15 16 17 18 19 21 22 23 24 25 27 33 34 35 36 37 40 41 42 43 44 46; stand-in: 28→11 | 0 |

<!-- end generated -->

## Tests

- `apps/game/tests/partner_species_clips_tests.cpp` (with `DWE_CONTENT`): every species `todas`, `todas_oculto` and
  `todas_oculto_mega` let in as a partner gets, through the field's steps (recipe, stand-ins, fallback), a clip for each
  clip of the set and each technique of its row that moves and is not its idle, the fallback fills nothing, and its own
  clips stay as the disc has them. The original's partner forms have no recipe and no stand-in, and keep their clips.
- `packages/engine/animation/tests/clip_synthesis_tests.cpp`: `keep: all` makes only the clips the model lacks, no
  donor technique and no effect map; with `DWE_CONTENT`, each recipe makes every clip its donor has.

## Limits

- A retarget moves the species like its donor: a dragonfly flaps like Kabuterimon, a goblin cheers like Gabumon. Bones
  with no counterpart (Myotismon's cape, Machinedramon's cannons, a lizard's tail) stay at rest under their parent.
- The two made-motion species move their body, head and arms in simple shapes, like the procedural character models.
