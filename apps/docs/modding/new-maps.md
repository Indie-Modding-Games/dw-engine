# Add a new map

A mod pack can bring maps that the original game does not have and connect them to the others through their exits. The
map editor (`dwe-mapper`, [module](https://github.com/Indie-Modding-Games/dw-mapper/blob/main/docs/mapper.md#new-map)) creates them in the target pack: the base
pack is not touched. Which files they are and what the game asks for: [Maps that a pack
adds](../formats/maps.md#maps-a-package-adds).

## 1. Open the content and choose the target

Build the editor from [dw-mapper](https://github.com/Indie-Modding-Games/dw-mapper) (its README has the steps) and open it:

```sh
dwe-mapper --content <content folder> --mods <mods folder>
```

In "File → Target" choose the mod pack where the map will go, or create one with "New mod pack…" (same as in
[Edit a map with the mapper](maps.md#2-choose-where-it-is-saved)).

## 2. Create the map

"Maps → New map…":

- **Id:** the name inside the pack (`a-z`, `0-9` and `_`). The map will be `<pack>:<id>`.
- **Name:** what the game shows on entering. It is written in Spanish and, until someone translates it, the same in
  English.
- **Zone:** the zone name it is grouped under in the list.
- **Template:**
  - **Copy of a map:** starts from a map that already exists (its camera, its collision and its NPCs). Its images are
    not copied: the new data say `assets_from: <map>` and the game takes them from there. Check "copy its images" if
    you are going to change the background. The original's exits are emptied, unless you check keeping them.
  - **Blank:** a free floor of the size you choose (in 128 px tiles, up to 35 tiles) seen from above. The background
    is a PNG of yours, which is copied into the pack (it must measure whole tiles and have at most 256 colors), or
    some gray squares to start.
- **Connect with:** an exit of another map (for example, one the town does not use) and the new map's exit to come
  back through. The two end up connected. If an exit had no cells, the editor gives it a two-cell door and the arrival
  a few cells inward; you can move them afterwards.

"Create" writes the files, re-reads the content and opens the new map. The other map's exit is written as a patch in
the same pack.

## 3. Adjust it

Edit the new map like any other ([Edit](maps.md#3-edit)): the collision, the exits, the NPCs. Ctrl+S saves it whole
in its own `data.yaml` (it belongs to the pack; no patch needed). To connect more exits open the **World** (M key) and
drag with Shift from one map to another: the graph also shows whether any path ended up broken, one-way only or with
the arrival inside a wall.

"Maps → Rename map…" and "Maps → Delete map…" only work for the maps the pack added. Deleting asks that no path leads
to the map beforehand.

## 4. Check it and play it

```sh
dwx validate --with <content folder>/base <mods folder>/<pack id>
```

It gives an error for a map with no entry, an entry with no data or a map with no background. Then start the game with
the same `--mods`; to go straight to the new map:

```sh
dwe-game --mods <mods folder> --new-game --start <pack>:<id>,<exit>
```

## Story

A map the pack added takes its story from `map/<pack>/<id>/story.lua`, next to its `data.yaml`. It is an ordinary Lua
module (no `dwx lua` header; it runs with the pack's [API version](lua-api.md)) that returns two keys, both optional:

```lua
local story <const> = story

return {
  on_enter = function()          -- the map head: every time the player enters
    story.set_bgm(12)            -- the music source (0xFF: silence)
    if story.trigger(20) then
      story.set_var(3, 1)
    end
  end,
  sections = {
    [0xFE] = function()          -- on entering, after on_enter, as the original's maps
      return story.ENDED
    end,
    [0x10] = function()          -- an NPC with script_id 0x10, or a collision cell of value 0x10
      story.warp_to("twna01", 1, 0xFF)
      return story.ENDED
    end,
  },
}
```

- **`on_enter`** is the map's map-head section: the original keeps one per map in `story/000.lua`, and an added map
  keeps it here. Before calling it the game points the map's sections at this module, so the field runs
  `sections[0xFE]` on entering, `sections[n]` when the player talks to an NPC whose `script_id` is `n` and the
  sections of the collision cells (51–79 stepping, 80–109 confirming), as with any map. There it chooses the music,
  decides with triggers and variables which NPCs appear (`story.spawn_npc`) and sets what the map needs.
- **Music:** `story.set_bgm(source)` in `on_enter`, with a source like the original's maps (1–28; the day or night
  variant comes on its own, [audio](../architecture/audio.md)). Without it the map keeps the music that was playing.
  The entry's `sound_id` is the map's sound bank, the one `story.play_sound(8, sound)` plays from.
- **Going to other maps:** `story.warp_to(map, exit, arrival)` takes a map's id (`"twna01"`, `"<pack>:<name>"`) or
  the original's number. Where a variable must hold a map, `story.map_number(id)` gives its number for this session;
  never store it in a save, because it depends on the mounted packs.
- The map's sections are those of script `0x8000 + <map number>`;. A map without `story.lua` enters with no section
  of its own.

Renaming or deleting the map in the mapper moves or deletes its `story.lua` with the rest of its folder.

## NPCs and entry flags

An added map brings its NPCs in its `data.yaml`. Another pack can add NPCs to any map with `npcs_add` in a
[patch](../formats/maps.md#patches): whole records that go after the data's, up to 8 in all. An entry of
`data/maps.yaml` can also say what the original keeps in tables of its own ([entry
flags](../formats/maps.md#entry-flags)): `concave: true` (an enemy behind a wall does not join a battle), `mist: true` (the
mist of the misty screens) and `arena: <n>` (the arena a cup on this map is fought in).

## Saved games

A game saved on an added map whose mod is not mounted loads at the field's start, with a notice
([save-and-load](../architecture/save-and-load.md#4-errors)).

## Bird transport

A destination of the bird transport (`rules/<id>/bird_transport.yaml`) can be an added map. Its `map` is the id and
`section` the section the trip runs instead of `travel_section`; the pack adds that section to the carrier's script
with a [patch](story.md#patches-per-section) and warps there by id:

```yaml
destinations:
  - { map: "my_mod:cave", entry: 0, trigger: 900, cost: 1500, section: 0x1300 }
```

```lua
[0x1300] = function()
  story.warp_to("my_mod:cave", 0, 0)
  return story.ENDED
end,
```

The menu shows the map's name from `data/maps.yaml`, the entry still goes to `entry_variable` and the story lock
never closes an added map. `dwx script-warps` follows both: a `story.warp_to` or a destination that names its map by id
takes the number the map table gives it, and `field/script_warps` writes the id; an id no pack has is an error.
An added map's destination may use the story's extra triggers (800 and up, see
[capacity](story.md#capacity)); one on an original map keeps the base's 0 to 799.

## What is not supported yet

The mapper's events panel only lists the original's numbered scripts.
