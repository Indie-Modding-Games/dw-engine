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
```

Copy the sample folder, rename it and change the id inside `species.yaml` to the same text.

## 2. The data: `species.yaml`

```yaml
format: 1
id: myname.cragmon
level: 4                  # 1 fresh, 2 in-training, 3 rookie, 4 champion, 5 ultimate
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
other species it cannot live without.

## 3. The model: `model.glb`

One skinned mesh on one armature, exported as binary glTF. Keep the size of the game's models: the sample is 180
units tall, and `size` in `species.yaml` should match yours. The texture goes inside the `.glb`.

The partner plays five animations, named and numbered like this:

| Animation | When it plays |
|---|---|
| `anim_00` | Standing still |
| `anim_01` | Standing still, tired or sick |
| `anim_02` | Walking |
| `anim_03` | Walking, tired or sick |
| `anim_04` | Running |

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

`chart.yaml` places its cell on the evolution chart next to another species:

```yaml
near: agum
```

`icon.png` is the chart icon: 32x16 pixels, the normal icon on the left half and the lit one on the right, 16x16 each.
Without it the cell borrows the icon of the species it is near.

## 7. Zip it

The zip holds the species folder at its root (or the folder's files directly). Only `.yaml`, `.glb`, `.png` and `.ogg`
files; at most 256 files and 64 MB.

```sh
zip -r myname.cragmon.zip myname.cragmon
```

On Windows, right-click the folder and pick *Send to › Compressed (zipped) folder*. Do not zip a parent folder that
holds the species folder one level deeper.

## 8. Install it in the launcher

Open the launcher's **Species** tab and drop the zip on the box, or press **Install from .zip…**. The launcher checks
it on the spot: the folder named as its id, `format: 1`, a valid id and level, the four required files and a real
`.glb`. If something fails, the message says which part (for example `folder:not-the-id`); fix it and install again,
which replaces the old copy.

An installed species is on and goes last in the load order. Use the switch to turn it off and the arrows to move it:
when two species declare the same edge differently, the one that loads later wins.

## 9. Play and read the load report

Press **Play** and start or load a game: the game loads the species that are on. When you come back to the
**Species** tab, its **Load report** says what was left out the last time and why:

| Note | What it means | What to do |
|---|---|---|
| `disabled` | The folder did not read, or a species it `requires` is missing | Read the reason: a YAML mistake, a key the format does not know, a file over the limits |
| `pruned` | One end of an edge is not installed | Install the other species, or remove the edge |
| `conflict` | Another species declares the same edge differently | Move the one that should win later in the order |
| `fallback` | A saved partner's species is not installed | Install it again; the save kept it |

"Everything loaded" means the game took all of it.

## 10. See it in game

- **The quick way.** In a game, press Ctrl+Shift+F9 together to open the developer menu and use *Evolve*: your
  species is in the list. Walk around to see the idle, walk and run animations.
- **The real way.** Raise the species of its `from:` edge (the base rookie for the sample) until it meets the
  requirements in `evolution.yaml`, and let it evolve.

If it stands still without moving its body, an animation is missing or has no `id` in its `extras`; if the model looks
huge, tiny or turned, compare its size and facing with the sample's `model.glb` and export again. Change the folder, zip it and
install it again: the next game start picks up the new version.
