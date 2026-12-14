# Make a new species, step by step

From an empty folder to your species walking in the game. You need the launcher with the game installed, a 3D tool
that exports binary glTF (`.glb`), such as Blender, and a text editor. Every file is described in
[species](species.md); this page is the order to make them in. The example is
[`sample.pebblemon`](https://github.com/Indie-Modding-Games/dw-engine/tree/main/packages/content/examples/species/sample.pebblemon),
a made-up champion that the base rookie can evolve into: start from a copy of it.

A species brings only your own work: never data, models, images or texts taken from the original
([asset policy](../legal/assets.md)).

## 1. Copy the sample and pick an id

The id is `author.name`: your name or nickname, a dot and the species' name, each part in lowercase letters, digits
and `_`. The folder must be called exactly like the id. Here it is `myname.cragmon`:

```text
myname.cragmon/
  species.yaml       # required
  model.glb          # required
  contract.yaml      # required
  text/en.yaml       # required
  text/es.yaml       # optional, one per language
  evolution.yaml     # optional
  chart.yaml         # optional
  icon.png           # optional
  sounds/*.ogg       # optional
```

Copy the sample folder, rename it and change the id inside `species.yaml` to the same text.

## 2. The data: `species.yaml`

```yaml
format: 1
id: myname.cragmon
level: 4                  # 0 egg, 1 fresh, 2 in-training, 3 rookie, 4 champion, 5 ultimate, 6 mega
type: 1
size: { radius: 90, height: 180 }
stats: { hp: 900, mp: 600, offense: 110, defense: 160, speed: 80, brains: 120 }
care:
  hunger_hours: [7, 12, 18]
  energy_cap: 60
  energy_usage: 2
  poop_timer: 20
  poop_size: 6
  favorite_food: meat
  weight: 25
  view: { x: 600, y: 200, z: -2000 }
```

`format`, `id` and `level` are required; the rest takes the sample's values until you tune it. `stats` are the stats
an evolution into it raises toward, `size` is its body for collisions (match your model), and `care` its hunger,
energy and toilet habits. Add `moves:` (at most 16 move ids) to choose its techniques, and `requires:` with the ids of
other species it cannot live without. `specialties: [3]` picks its specialties (fire when left out), and `finisher:`
gives it a finisher of its own, named in its texts ([specialties and finisher](species.md#specialties-and-finisher)).

`care: { free: true }` makes a care-free partner: it never gets hungry (it refuses food, which stays in the bag;
medicine and evolution items still work), sleepy, tired, sick or injured, never needs the toilet, keeps its discipline
at 100 and never sulks. Praise and Scold are greyed out for it. It still ages and dies of old age as usual. Left out,
`free` is false and the care runs as for any other species.

The game's chibi style (on by default) draws a model that is not from the original game with the original's
proportions, a bigger head and shorter limbs, keeping its size. If your model is already stylised, add `chibi: false`
and it is always drawn as you made it; the player's chibi setting still decides for every other model. The game's log
tells what the style decided for your model (`chibi style: .../<author>/<name>/model ...`).

## 3. The model: `model.glb`

One skinned mesh on one armature, exported as binary glTF. Keep the size of the game's models: the sample is 180
units tall, and `size` in `species.yaml` should match yours. The texture goes inside the `.glb`, as a PNG of at most
2048 × 2048 (a larger one is refused when you install the zip); 1024 × 1024 is plenty for a partner, and up to
512 × 512 the game sharpens it with its upscaler.

The partner plays five animations, named and numbered like this:

| Animation | When it plays |
|---|---|
| `anim_00` | Standing still |
| `anim_01` | Standing still, tired, sleepy, injured or sick |
| `anim_02` | Walking |
| `anim_03` | Walking, tired, sleepy, injured or sick |
| `anim_04` | Running |

It is tired from 80 tiredness on. The walks and the run may stay in place: when the model's clips have no root motion
the game moves the partner at its own walk and run speeds, in the field and in battle. Every other clip the game's own
partners play is optional: add it with the same name and number and the game plays it; without it, the game plays a copy
of the nearest clip the model has. A copy of a clip that loops plays one pass where the game's own clip ends (*once*),
so a scene that waits for the clip goes on. Ticks are at 20 per second; the starting partner's column says how long its
clip is and whether it loops (*loop*) or ends (*ends*), a good guide for yours.

| Animation | When it plays | Starting partner | Without it |
|---|---|---|---|
| **Field** | it stops next to the player and shows its first need, or its mood without one | | |
| `anim_05` | Happy (happiness 31 or more) | 67, ends | `anim_00` |
| `anim_07` | Unhappy (happiness below -30) | 93, ends | `anim_00` |
| `anim_14` | Injured or sick | 21, loop | `anim_01` |
| `anim_15` | Hungry | 97, ends | `anim_01` |
| `anim_16` | Needs the toilet | 45, ends | `anim_01` |
| `anim_17` | Sleepy | 51, ends | `anim_01` |
| `anim_18` | Tired | 21, loop | `anim_01` |
| `anim_19` | Sulking | 11, loop | `anim_00` |
| **Care** | | | |
| `anim_08` | Eats: a meal it takes, a poop pile | 51, ends | `anim_00` once |
| `anim_09` | Lies down to sleep | 25, ends | `anim_01` once |
| `anim_10` | Crouches: the toilet, a poop on the ground | 51, ends | `anim_01` once |
| `anim_11` | Cheers: praised, a meal it likes, the yawn before sleeping, the end of an evolution or a rebirth | 51, ends | `anim_05`, else `anim_00` once |
| `anim_12` | Scared: scolded, after a poop on the ground, the burst before an evolution or at death | 41, ends | `anim_07`, else `anim_01` once |
| `anim_13` | Refuses a meal | 41, ends | `anim_07`, else `anim_00` once |
| `anim_25` | Scolded right after refusing or a poop on the ground | 10, holds its last tick | `anim_12`, `anim_07`, else `anim_01` |
| **Gym** | | | |
| `anim_22` | Learns at the brains course | 25, ends | `anim_00` once |
| `anim_27` | Lifts at the HP course | 21, loop | `anim_00` |
| `anim_12`, `anim_37`, `anim_46` | Meditates (MP), guards (defense), punches (offense) | as below | as below |
| **Death** | the fade, dissolve and timing are effects | | |
| `anim_44` | Gets up one last time, when it dies with no life left | 21, ends | `anim_00` once |
| `anim_28` | Reborn, as the new baby | 21, ends | `anim_11`, `anim_05`, else `anim_00` once |
| **Battle** | | | |
| `anim_33` | Stance | 17, loop | `anim_00` |
| `anim_34` | Weak stance: HP at a fifth or less, poisoned, stunned, squashed | 21, loop | `anim_01` |
| `anim_35` | Walks, weak | 17, loop | `anim_03`, else `anim_02` |
| `anim_36` | Walks | 13, loop | `anim_04`, else `anim_02` |
| `anim_37` | Blocks a hit | 9, ends | `anim_00` once |
| `anim_40` | Takes a hit | 41, ends | `anim_01` once |
| `anim_41` | Takes a hit from behind | 41, ends | `anim_40`, else `anim_01` once |
| `anim_42` | Victory pose | 51, ends | `anim_11`, `anim_05`, else `anim_00` once |
| `anim_43` | Falls, knocked out | 21, ends | `anim_01` once |
| `anim_46` to `anim_61` | The technique in slot 1 to 16 of its `moves`; a finisher holds its first tick while it charges | 25 to 41, ends (8 slots) | `anim_46`, else `anim_00` once |

An evolution plays `anim_12` on the old form and `anim_11` on the new one; the break-up of the body, the light and
the camera are effects, not clips. No other clip number is asked for.

The game finds each clip by the number in its glTF `extras`, so every animation carries them. The sample's idle,
20 ticks per second, 2 ticks long, looping forever:

```json
{ "name": "anim_00",
  "extras": { "id": 0, "ticksPerSecond": 20, "tickCount": 2, "frameCount": 2, "endsInLoop": true,
              "loops": [{ "firstTick": 0, "lastTick": 1, "count": 255 }] } }
```

- Bake one key per tick (in Blender, set the scene to 20 fps and export with *Always Sample Animations*):
  `tickCount` and `frameCount` are then the number of frames.
- A looping clip needs `endsInLoop: true` and a last loop that ends on its last tick; `count: 255` means forever.
- Only linear or step keys; no shape keys.

In Blender, give each action these values as custom properties and export with *Include › Custom Properties* on: they
end up in the animation's `extras`. A list such as `loops` is easiest to set from Blender's Python console:

```python
action = bpy.data.actions["anim_00"]
action["id"] = 0
action["ticksPerSecond"] = 20
action["tickCount"] = action["frameCount"] = 20
action["endsInLoop"] = True
action["loops"] = [{"firstTick": 0, "lastTick": 19, "count": 255}]
```

## 4. The contract: `contract.yaml`

It says which skeleton and animations the model has:

```yaml
model: model.glb
skeleton: "myname:cragmon"
joint_parents: [-1, 0, 1, 1]
animations: [anim_00, anim_01, anim_02, anim_03, anim_04]
```

`skeleton` is your id with a colon. `joint_parents` has one entry per joint of the skin, in the skin's order: the index
of its parent joint, or `-1` for the root. This script (Python 3, nothing to install) prints both lists from your
model, so you can paste them:

```python
import json, struct, sys

data = open(sys.argv[1], "rb").read()
gltf = json.loads(data[20:20 + struct.unpack("<I", data[12:16])[0]])
joints = gltf["skins"][0]["joints"]
parent = {child: n for n, node in enumerate(gltf["nodes"]) for child in node.get("children", [])}

def parent_joint(joint):
    node = parent.get(joint)
    while node is not None and node not in joints:
        node = parent.get(node)
    return -1 if node is None else joints.index(node)

print("joint_parents:", [parent_joint(j) for j in joints])
print("animations:", [a.get("name") for a in gltf.get("animations", [])])
```

```sh
python3 contract_lists.py myname.cragmon/model.glb
```

## 5. The texts: `text/<lang>.yaml`

`text/en.yaml` is required; add `de`, `es`, `fr`, `ja`, `ko`, `pt`, `ru` or `zh` as you like. A language without a
file shows the English text.

```yaml
name: "Cragmon"
description: "A stone champion that guards mountain paths."
finisher: "Crag Crusher"      # only with a finisher: in species.yaml
```

## 6. Optional: evolution, chart and icon

`evolution.yaml` connects it to other species. Base species are named by their bare id (`agum` is the base rookie);
yours and other modders' by their full id. This edge lets the base rookie evolve into it:

```yaml
from:
  - species: agum
    requires: { stats: { defense: 100, brains: 100 }, care_mistakes: { max: 3 }, weight: 25, battles: { min: 5 } }
    priority: 40
```

Use `to:` for the species it evolves into. `requires` takes `stats`, `care_mistakes: {max}`, `weight`, `discipline`,
`happiness`, `battles: {min | max}` and `techniques`; a higher `priority` puts the edge before the others of the same
species. An edge whose other end is not installed is simply left out.

A Mega (`level: 6`) is reached the same way, with an edge from an ultimate: that ultimate checks again at 120 hours
of its counter, and your edge's `requires` decide whether it evolves ([levels](species.md#levels)):

```yaml
from:
  - species: mgdr
    requires: { stats: { offense: 400, speed: 350 }, care_mistakes: { max: 5 }, battles: { min: 50 } }
```

`chart.yaml` places its cell on the evolution chart next to another species:

```yaml
near: agum
```

`icon.png` is the chart icon: 32x16 pixels, the normal icon on the left half and the lit one on the right, 16x16 each.
Without it the cell borrows the icon of the species it is near.

## 7. Optional: sounds

Without sounds your species borrows the generic ones. To give it its own, put Ogg Opus files in the folder and name
them in `species.yaml` by sound key ([the keys and what plays each one](species.md#sounds)):

```yaml
sounds:
  like: piyo                  # optional: a base species whose sounds play where you have none
  happy: sounds/happy.ogg     # voice: happy, cheering, the victory pose
  cry: sounds/cry.ogg         # body: the victory pose, cheering
  step: sounds/step.ogg       # shared: walking and running
```

- **The events.** Voices: `sleep`, `happy`, `scolded`, `refuse`, `complain`. Body: `cry`, `charge`, `attack`.
  Shared: `step`, `eat`, `hit`, `fall`, `poop`. Give a file to any of them; the rest play the `like` species' sound,
  or the generic one.
- **`like` alone** (`sounds: { like: piyo }`) gives it every sound of that base species.
- **A clip you did not make** still makes its sound: the copy that stands in for it (step 3) plays the event's
  sound on its first tick, so a `happy` file is heard even without a happy clip.
- **When it plays.** A sound plays on the tick of a clip that marks it, in the animation's `extras` (Blender: a custom
  property of the action, like `loops`). For steps, mark the ticks where a foot lands on the walk and run clips:

  ```python
  bpy.data.actions["anim_02"]["sounds"] = [{"tick": 3, "sound": "step"}, {"tick": 11, "sound": "step"}]
  ```

- **The format and the limits.** Ogg Opus, mono or stereo, at most 1 MB and 10 seconds, recorded at 8 to 48 kHz, file
  names in `a-z`, `0-9`, `_` and `/`. For example, `ffmpeg -i happy.wav -c:a libopus -b:a 48k sounds/happy.ogg`.
- **Your own work.** Record or make the sounds yourself; never cut them from the original game or from anyone
  else's work ([asset policy](../legal/assets.md)).

## 8. Zip it

The zip holds the species folder at its root (or the folder's files directly). Only `.yaml`, `.glb`, `.png` and `.ogg`
files; at most 256 files and 64 MB.

```sh
zip -r myname.cragmon.zip myname.cragmon
```

On Windows, right-click the folder and pick *Send to › Compressed (zipped) folder*. Do not zip a parent folder that
holds the species folder one level deeper.

## 9. Install it in the launcher

Open the launcher's **Species** tab and drop the zip on the box, or press **Install from .zip…**. The launcher checks
it on the spot: the folder named as its id, `format: 1`, a valid id and level, the required files, a real `.glb`, its
textures at most 2048 × 2048 and the `sounds` files. If something fails, the message says which part (for example
`folder:not-the-id`); fix it and install again, which replaces the old copy.

An installed species is on and goes last in the load order. Use the switch to turn it off and the arrows to move it:
when two species declare the same edge differently, the one that loads later wins.

## 10. Play and read the load report

Press **Play** and start or load a game: the game loads the species that are on. When you come back to the
**Species** tab, its **Load report** says what was left out the last time and why:

| Note | What it means | What to do |
|---|---|---|
| `disabled` | The folder did not read, or a species it `requires` is missing | Read the reason: a YAML mistake, a key the format does not know, a file over the limits |
| `pruned` | One end of an edge is not installed | Install the other species, or remove the edge |
| `conflict` | Another species declares the same edge differently | Move the one that should win later in the order |
| `fallback` | A saved partner's species is not installed | Install it again; the save kept it |
| `fallback` (`species_sound`) | A sound file did not play, or `like` names no base species: the next sound plays | Read the reason: a missing file, not Ogg Opus, over the limits |

"Everything loaded" means the game took all of it.

## 11. See it in game

- **The quick way.** In a game, press Ctrl+Shift+F9 together to open the developer menu and use *Evolve*: your
  species is in the list. Walk around to see the idle, walk and run animations.
- **The real way.** Raise the species of its `from:` edge (the base rookie for the sample) until it meets the
  requirements in `evolution.yaml`, and let it evolve.

If it stands still without moving its body, an animation is missing or has no `id` in its `extras`; if the model looks
huge, tiny or turned, compare its size and facing with the sample's `model.glb` and export again. Change the folder, zip it and
install it again: the next game start picks up the new version.

## 12. Optional: make an egg

An egg lets your baby hatch when a partner is reborn ([eggs](species.md#eggs)). It is one more species folder, with
level 0, `text/en.yaml` and an `evolution.yaml` that names the baby:

```yaml
# myname.cragegg/species.yaml
format: 1
id: myname.cragegg
level: 0
stats: { hp: 100, mp: 120, offense: 8, defense: 8, speed: 8, brains: 8 }   # the baby hatches with these
shell: 1                  # without egg.png: which base egg it looks like, 0 to 3
```

```yaml
# myname.cragegg/evolution.yaml
to:
  - species: myname.cragling   # a level 1 species
```

Every egg is the same egg as the base ones, and yours brings only its paint. For your own look, add an `egg.png` of
128x64: its shell wrapped round the egg like a world map ([the egg skin](species.md#the-egg-skin) explains the layout
and has a template to paint over). The game puts it on the egg in the box, in the rebirth scene and on the pieces that
fly off when it hatches, and draws its box icon from it. Do not add a `model.glb`: the launcher refuses an egg with one
(`model.glb:egg`), and an `egg.png` that is not a 128x64 PNG (`egg.png:size`, `egg.png:not-png`). Zip and install it
like any species; after a death, the egg box offers it after the four base eggs.
