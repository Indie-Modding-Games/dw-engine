# Story API

The original game's event scripts reach the engine as Lua modules that `dwx extract` writes in `story/<n>.lua`
([format](../formats/scripts.md#lua)). Each script command is a call to the `story` table. This page says how those
functions are named and the keys of their texts, which is what a mod sees and can replace.

> Status: the game publishes `story` in its story VM and `LuaApiVersion` is **1.10.0**: a mod uses it from its entry
> script and its events ([Lua API](lua-api.md)), and the triggers and variables hold as many as the ruleset says
> ([capacity](#capacity)).
>
> **CONTRACT CHANGE (2026-10-23).** `story.play_sound(slot, sound)` plays the slot's sound (0 and 1, the system
> banks; 8, the map's) and goes on without waiting; `story.set_bgm(source)` sets the source's music (it restarts it
> even if it is the same; `0xFF` stops it) and `story.stop_bgm(operand)` stops it
> ([audio](../architecture/audio.md#64-effects-in-detail)). Before they were markers that made no sound; with
> them `LuaApiVersion` goes from 1.2.0 to **1.3.0**.
>
> **CONTRACT CHANGE (2026-12-11).** `story.warp_to(map, exit, arrival)` also takes a map's id (`"twna01"`,
> `"<pack>:<name>"`) besides the original's number, and `story.map_number(id)` gives a map's number for this session.
> The maps a pack adds run their own story module ([new maps](new-maps.md#story)). With them `LuaApiVersion` goes from
> 1.4.0 to **1.5.0**.
>
> **ADDITION (2026-12-11).** The [service orders](#service-orders) arrive (`teach_brains_move`, `clear_island_poop`,
> `wind_evolution_check`, `evolve_partner`, `pack_mounted`). With them `LuaApiVersion` goes from 1.5.0 to **1.6.0**.
>
> **ADDITION (2026-12-12).** The orders of the [extended dialect](#extended-dialect) arrive. With them
> `LuaApiVersion` goes from 1.6.0 to **1.7.0**.
>
> **ADDITION (2026-12-23).** The [figure orders](#figures) and the [whole view](#whole-view) arrive. With them
> `LuaApiVersion` goes from 1.7.0 to **1.8.0**.
>
> **ADDITION (2026-12-25).** A patch says where the [pieces that face a place](#pieces-that-face-a-place) look
> (`faces`, `story.hours`, `story.shows_facing`). With them `LuaApiVersion` goes from 1.9.0 to **1.10.0**.

## Names

A `story` function is named like the command in the listing (`story.show_textbox`, `story.play_sound`), except those in
this table, which the API renames with the engine's vocabulary (species, partner, NPC, variable). The YAML listing
(`script/dg/<n>.yaml`) keeps the original names: it is the contract with `dw1fe` and does not change.

| Listing command | `story` function | What it does |
|---|---|---|
| `store_digimon_type` | `store_partner_species` | Stores the partner's species number in a variable; 255 for a species without one (a pack's) |
| `store_digimon_value` | `store_species_type` | Stores in a variable the type (`type` field of `data/digimon`) of the species held in another |
| `load_digimon` | `load_species_model` | Loads a species' model |
| `set_digimon` | `spawn_npc` | The NPC of a map slot appears, if it is of that species |
| `call_digimon_routine` | `call_partner_routine` | Runs a fixed routine of the partner |
| `unload_digimon` | `unload_species_model` | Unloads a species' model |
| `set_pstat` | `set_var` | Gives a value to a story variable |
| `add_to_pstat` | `add_to_var` | Adds to a story variable |
| `reduce_pstat` | `reduce_var` | Subtracts from a story variable |
| `copy_pstat` | `copy_var` | Copies a story variable into another |

The operands are renamed the same way: the `digimon` operand is called `species` and the `pstat` operand `var`, in the
Lua comments.

The entities that are not NPCs are `story` constants: `story.PLAYER` (the player's character, `tamer` in the listing)
and `story.PARTNER` (the partner).

The table lives in a single place, `packages/formats/src/script/ScriptStoryApiNames.cpp`, and the words that no generated
name may contain, in `ForbiddenNameWords` (`packages/formats/src/ScriptStoryApiNames.hpp`). A test
goes through all the commands and their operands, and the converter and disc tests look at each generated module.

## Text keys

A `show_textbox` or a `set_selection` does not carry its text in the Lua: it carries a key, and the text is in
`text/<language>/story_<n>.yaml`.

- The key is `story_<n>.text.<offset>`: `<n>` is the script id with three digits (`000` for `MAPHEAD.SCN`, which the
  game loads as script 0; `001`–`221` for those of `DG.SCN`, the same number as the `script_id` of a map's NPCs) and
  `<offset>` that of the command in the listing, with four hexadecimal digits. Example: `story_049.text.04c0`.
- In the text file the key goes without the file prefix: `text.04c0: "..."`.
- `dwx extract` writes the English (`text/en/`). A language without the key uses the English.

## Patches per section

To change an event you do not need to copy the whole `story/<n>.lua`. A pack brings `story/patches/<name>.lua` (the
name is free) that returns the script it patches and its sections:

```lua
-- story/patches/open_door.lua of a mod
return {
  script = 49,
  sections = {
    -- Replaces section 0x51 of script 49.
    [0x51] = function()
      story.set_trigger(203)
      return story.ENDED
    end,
    -- Wraps 0x52: does something first and lets the original go on.
    [0x52] = function(original)
      story.set_var(5, 1)
      return original()
    end,
  },
}
```

- Each function receives `original`, the section it replaces (or `nil` if the script does not have it: a patch can
  also add new sections). The sections the patch does not name remain those of the script.
- `return original()` lets the original run whole, waits and jumps included. To do something **after**, keep what it
  returns and return it at the end: `local r = original(); story.set_var(5, 2); return r`. That way a
  `return story.ENDED` from the original still ends the script.
- A section returns `story.ENDED` (ends the script) or nothing (returns to whoever called it), like those of the
  script.
- The patch runs in its pack's environment (the pack's sandbox and memory quota) with the same `story` API.
- If two packs patch the same section, the one higher in the stack wins (layer and priority of the `pack.yaml`) and
  the log says so. `original` is always the script's section (or its rewrite, below), not that of the patch that lost.
- A pack that rewrites the story (an expansion that changes many events) puts its sections under `rewrites` instead
  of `sections`: `return { script = 49, rewrites = { [0x51] = function() ... end } }`. A rewrite takes the place of the
  script's own section, so the `sections` patches of every pack, below it in the stack or above, still run over it
  and get it as `original`: the rewrite changes the event, the other packs' fixes and improvements keep wrapping it.
  A rewrite has no `original` (`function()`, a parameter is an error). Of two rewrites of a section the higher one
  wins, as with `sections`. A patch may have both tables; `dwx script-warps` and the map editor read both.
- A patch that does not load (Lua that does not compile, no `script`, a section outside 0–65535) is left out with an
  error in the log and the game uses the script's section. `dwx validate` checks that the Lua compiles. It also warns about
  `story.entity_walk_to(PLAYER, x, z, run, ...)` aimed less than half a step (11 units walking, 26 running) from an
  edge of its 100-unit cell: the walk ends only in that cell, and in the original such a walk could turn the player in
  place for ever. The warning names the cell's centre, which is always safe.
- The section numbers are those of the script: in the generated Lua they appear as `[0x0051] = routines.at_...`.
- With the game open and the [control channel](../guides/remote-control.md#live-map-editing), `reload_map`
  makes the modules and the patches be read again from the packs at the next section that runs: a new patch or an
  edited `story/<n>.lua` applies without restarting, and the triggers, the variables and the session stay the same.
  It is not reloaded while a section is running.
- `dwx script-warps` ([script warps](../architecture/script-warps.md#from-the-lua)) applies the patches the same way
  as the game before extracting the map changes, so a patch's `story.warp_to` reaches `field/script_warps`. The walk
  only follows what it can read: `original()` as in a subroutine (`return original()`, or
  `if original() == ENDED then return ENDED end` and carry on), not stored in a variable (`local r = original()`).
  Numbers can be named at the top (`local Whamon <const> = 5`), and code shared as `local function say(key) ... end`, as
  long as each call gives values known beforehand: numbers, texts, sums of them or the option of a choice. The option can be
  tested by several `if`s, and a test can group others: `(a and b) or (c and d)`. Other locals cannot (write the test
  inline). A patch like that runs fine in the game, but `dwx script-warps` fails and
  names the patch's file and its line. The map of a `story.warp_to` can be a number or a map's id
  (`story.warp_to("my_mod:cave", 1, 0xFF)`): the id takes the number the map table gives it, and one no pack has fails.
- A patch does not see the module's `routines`: it runs in its own environment. If a section needs shared code from the
  script (the `return routines.at_0100()` of the generated Lua), the patch brings its copy as a private routine: at
  the top, `local routines = {}` and then `function routines.<name>() ... end` (without parameters and without
  `original`). Inside the patch, `routines.<name>` is always its own; one the patch does not define is an error of
  `dwx script-warps` with its line (in the game it would fail when run). The sections the patch does not touch keep
  using the module's. This is how the map editor saves an edited section:

  ```lua
  local routines = {}

  function routines.at_0100()
    story.set_var(5, 2)
    return story.ENDED
  end

  return {
    script = 900,
    sections = {
      [0x51] = function(original)
        story.set_trigger(73)
        return routines.at_0100()
      end,
    },
  }
  ```

## Edit events with the mapper

The [map editor](https://github.com/Indie-Modding-Games/dw-mapper/blob/main/docs/mapper.md#events) writes these patches for you:

1. Open the content and the map, choose the mod pack in "File → Target" and turn on the **Events** layer (key 0). The
   "Events" panel lists what the map does on entering, on stepping or pressing on each trigger cell and on talking
   to each NPC, with the section that runs and the patch that provides it, if any.
2. A click on an event (in the panel or on the canvas) opens its section. In "Structure", choose a line and change its
   fields: a dialog's text, a trigger's number, an `if`'s condition. The palette adds commands and the "Lua" tab
   lets you write the section by hand. Ctrl+Z undoes.
3. Ctrl+S saves `story/patches/<pack>_<script>.lua` with the changed sections (and the routines they use, as private
   routines) and the text lines in the pack's `text/<language>`. If the pack already had a patch for that script,
   that one is edited.
4. With the game open and connected ([Live](https://github.com/Indie-Modding-Games/dw-mapper/blob/main/docs/mapper.md#live)), "Test" puts the game's story in the
   state the section needs, reloads the map, takes the player to the event and shows what changed.

If the change adds or moves a `story.warp_to`, extract `field/script_warps` again with `dwx script-warps` (the editor
does it by itself if it knows where `dwx` is, in "File → Settings…"). If it changes which NPCs a map head (script 0)
places, write `field/npc_spawns` too with `--spawns`, so co-op shows them coming and going at once. Before publishing, run `dwx validate` on the mod.

## Edit scenes with the timeline

A scene (the player walks, the camera follows, someone talks) is better edited in time than line by line. In the
section editor, "Timeline" opens the [section as tracks](https://github.com/Indie-Modding-Games/dw-mapper/blob/main/docs/mapper.md#sequences): one per character, the
camera, the texts, the sound, the waits and the rest of the state.

1. Move the cursor along the ruler to see each one on the map where they would be at that frame (20 per second).
   Striped blocks are estimates: the editor does not know how long the player takes to read a text or how long an
   animation lasts.
2. Change the scene: drag the diamond at the end of a movement on the map to change where it goes, the edge of a
   `delay` to lengthen it, "Before" and "After" to change the order, or add commands at the cursor (right click on the
   map: "Walk here", "Camera here"). Remember that walking does not wait: if what follows has to wait for it to
   arrive, a `wait_for_entity` is needed.
3. Ctrl+Z undoes each step; Ctrl+S saves the section in the pack's patch, like any other edit.
4. With the game connected, "Play" starts the saved section and "Play from here" starts it at the chosen command, with
   everyone placed where they would be, saving nothing. Pause and "+1 frame" to go slowly; "Follow the game" takes the
   cursor to the command it is at. If the drift between the game and the model is large, look at the estimated block
   from before.

## Service orders

Orders the original's scripts never had, for a pack's own story (a town that sells services, a scene that changes the
partner). They run in a section like any other order and do not wait.

| Function | What it does | Returns |
|---|---|---|
| `story.teach_brains_move()` | The partner learns the move the brains course would teach it next, as if the roll always won; a move with a weight of 0 is never taught | the move's id, or `nil` when the course has nothing left for it |
| `story.clear_island_poop()` | Every poop pile on the island goes away | nothing |
| `story.wind_evolution_check()` | The partner lives the hours left to its next evolution check: they come off its lifetime and add to its age; the clock, the care and the stats stay. The check runs on the next frame | `"wound"`, `"no_check"` (no check ahead, already due or an evolution held) or `"no_life"` (the hours would use up its life; nothing changes) |
| `story.evolve_partner(id)` | The partner evolves into the species with that id, a pack's too (`"my_mod:my_species"`), as a scene's evolution does | `true` if it evolved; an unknown species is an error |
| `story.pack_mounted(id)` | Whether a pack with that id is mounted | `true` or `false` |

```lua
if story.pack_mounted("my_mod") and story.money() >= 1000 then
  story.reduce_money(1000)
  story.clear_island_poop()
end
```

## Stalls

A stall is a counter that only sells its own items, in any amount through the shop's amount box, at each item's value
and with no baby discount. The stalls are a list in the ruleset's `shop` section (`rules/<id>/shop.yaml`), each a
list of item ids, a pack's too:

```yaml
stalls:
  - [giant_meat]
  - [supercarrot, my_mod:radish]
```

A section opens one with the engine's routine 264 and the stall's place in that list in variable 254; the script
waits until the player leaves it (backing out of the list leaves the stall, and a purchase goes back to the list):

```lua
story.set_var(254, 1) -- var, value
story.call_routine(264)
```

A number the list does not have closes at once (the log says so). The game's own stalls are the meat farm's sales
(`story/patches/meat_farm_207.lua`): with the `bulk_trades` option on (the default), once today's meat is given,
"Buy" opens stall 1 (the vegetables) or stall 0 (the Giant Meat) instead of selling one at a time; off, the farm is
the original's. Routine 261 answers 1 for improvement 3 (bulk trades) while the option is on.

## Additions to the original's maps

A way in, a character or an event that a pack puts on one of the original's maps asks first whether additions are on.
Routine 261 answers 1 for improvement 5, and 0 while the options that change the original's rules (card packs, boosted
techniques, poop cleanup, battle bits and roaming rares) are all on their classic side, as the
[Classic style](../architecture/game-variants.md#classic-or-retail) and Classic Enhanced leave them:

```lua
story.set_var(254, 5) -- var, value
story.call_routine(261)
if story.var(254) == 1 then
  -- the way in
end
```

Improvement 6 is the option Island maps (`map_art`): 1 while the renewed maps are on. The answer changes as soon as the
player changes the option, so ask it on the way in and never on the way out. In co-op the host decides: a guest gets the
answer of the host's option when it joined, whichever drawings it sees.

## New game interview

The opening asks the original's questions, whose last answer picks the first partner. A pack can ask its own instead
with `data/new_game_interview.yaml` ([schema](https://github.com/Indie-Modding-Games/dw-engine/blob/main/packages/content/schemas/new_game_interview.schema.json)):
the greeting, the naming and the closing lines stay the original's; only the questions change.

```yaml
axes:                      # each axis picks its trait with the most points
  - [fire, ice]
  - [bold, calm]
questions:                 # asked in order
  - id: element
    intro: my_mod.element_intro   # optional: a line said before the choices
    prompt: my_mod.element        # the choices' first row
    answers:                      # 2 or 3
      - {text: my_mod.warm, points: {fire: 2}}
      - {text: my_mod.cold, points: {ice: 2}}
results:                   # the grid: traits -> first partner
  - {id: fire_bold, traits: [fire, bold], partner: agum}
  - {id: ice_calm, traits: [ice, calm], partner: my_mod:pebble}
```

- The texts are keys of the pack's text table (`localization/<language>/my_mod.yaml`).
- A tie in an axis goes to the trait the latest answer gave points to, then to the first listed. The result whose
  traits are all picked wins (the one with the most traits if several are); with none, the one that matches the most.
  The first in the table wins a tie.
- Packs compose the table by entries: a mod adds questions (`my_mod:<name>`, asked after the ones below) and replaces
  results by id; its `axes` replace the ones below. Without the table, or with one that does not read (the log says
  why), the original's questions run.

## Names of triggers and variables

The story works with numbers (triggers 0–799, variables 0–255). `story/names.yaml` of the `game` pack gives a label to
those the engine uses for something (medals, items on the player's page, music…), so that the tools show them by name
([schema](https://github.com/Indie-Modding-Games/dw-engine/blob/main/packages/content/schemas/story_names.schema.json)):

```yaml
triggers:
  364: medal_00
variables:
  245: music_mode
```

A mod can bring its own `story/names.yaml` (it wins by ID, whole). The names change nothing in the game.

## Capacity

The original has 800 triggers (0–799) and 256 one-byte variables (0–255), and marks each species as "raised" with the
trigger `0x200 + number`, only for the first 63. A ruleset extends all that in its `story` section, with `capacity`
(the original adds nothing):

```yaml
capacity:
  extra_triggers: 64           # triggers 800–863
  extra_variables: 4           # variables 256–259
  extra_variable_max: 100000   # the highest value of an extra variable (the original's stay at variable_max)
  extra_raised:                # "raised" for the species from the 63rd on
    first_trigger: 800         # species 63 uses 800, 64 uses 801…
    species: 32                # how many species it covers; must fit in the extra triggers
```

- What is added is numbered after the original's, so the original's numbers do not change. The story commands
  (`set_var`, `add_to_var`, `copy_var`…) limit each variable to its range: 0–`variable_max` for the original's and
  0–`extra_variable_max` for the extra ones.
- Limits: 65,536 extra triggers and 4,096 extra variables. `extra_raised` must stay within the extra triggers; a
  species outside all the ranges is still marked separately, as before.
- **Saved games.** The save's `story` section is at version 2: `triggers` holds all the triggers (bytes in
  hexadecimal) and `extra_variables` the extra variables. A version 1 game loads unchanged. If it is loaded with a
  smaller ruleset (without the mod that enlarged the capacity), what does not fit is discarded, with a warning in the
  log when something was set.

## Pack registers and recruits

An engine addition for packs whose story needs more than the triggers and variables of the ruleset:

| Function | What it does |
|---|---|
| `story.wreg(n)` / `story.set_wreg(n, value)` | Wide registers 0–63, whole 32-bit numbers. 0–15 are saved; 16–63 are scratch and start at 0 on every load |
| `story.items_with_keeper(item)` | How many of the item there are in the bag plus what the item keeper holds of it; the bag's count alone when there is no keeper |
| `story.recruited(id)` | Whether the species with that id joined the city |
| `story.set_recruited(id[, joined])` | Marks it as joined (`true` by default) or not |

A species in the city rules' range (`first_species`–`end_species`) joins by its recruit trigger, as the original's
scripts do, so `story.recruited("nume")` and the trigger agree. Any other species, a pack's included
(`"my_mod:pebble"`), is kept by id. Both live in the save's `story_pack` section; a save without it starts with
none.

`dwx script-warps` reads `story.recruited(id)` and `story.partner_species() == id` (or `~=`) in an `if`; any other
use of either inside a condition is an error with its line, and `story.set_recruited` runs nothing it follows ([script warps](../architecture/script-warps.md)).

### Extended dialect

Scripts written for a 16-bit extension of the original's interpreter (`ScriptDialect::Extended`,
[format](../formats/scripts.md#extended-dialect)) lift to these orders. A pack can also call them by hand:

| Function | What it does |
|---|---|
| `story.copy_wreg(source, target)` | Copies a wide register into another |
| `story.add_to_wreg(n, value)` / `story.reduce_wreg(n, value)` | Adds to or takes from a wide register |
| `story.store_partner_species_wide(n)` | The partner's species number on the disc into register `n`; -1 for a species without one (a pack's) |
| `story.partner_species()` | The partner's species id (`"agumon"`, `"my_mod:pebble"`) |
| `story.load_species_model_wide`, `story.unload_species_model_wide`, `story.spawn_npc_wide`, `story.warp_to_wide` | The same as the orders without `_wide` |
| `story.spawn_daily_item(item, column, row[, pickup[, map]])` | `spawn_item`, but a spot taken stays empty until the next in-game day, with or without the ruleset's `daily_pickups`. `map` (an id) lays it only on that map; `pickup` is not needed (a spot is its map and cell) |

#### Items by id

Every order and read that names an item takes the original's item number or an item's id as a string:
`story.give_item`, `story.remove_item`, `story.spawn_item`, `story.spawn_chest`, `story.spawn_daily_item`,
`story.items` and `story.items_with_keeper`. A pack's items have no fixed number (the engine numbers them after the
original's, and the number depends on the packs mounted), so a script names them by id:

```lua
story.give_item("my_mod:claw", 1)
if story.items("my_mod:claw") >= 1 or story.items_with_keeper(39) >= 3 then
  story.remove_item("my_mod:claw", 1)
end
```

A number finds only the original's items; an id finds any item. A script converted from a disc that numbers its own
items past the original's gets their ids when the converter is given the items' ids by number (`LuaModuleName::items`,
[format](../formats/scripts.md#extended-dialect)); the numbers it does not name stay numbers.

### Figures

A map's [figures](../formats/maps.md#figures) are named by their `id`, and `x` and `z` are the map's own units, as in
its data. The orders change only the map in front of the player:

| Function | What it does |
|---|---|
| `story.figure_move_to(id, x, z)` | The figure slides there in a straight line at its `pace`. It stays where it is when it does not fit there: a wall, another figure or somebody stands in the way |
| `story.figure_place(id, x, z)` | Puts it there at once; whoever stands there steps aside |
| `story.reset_figures()` | Puts every figure of the map back where the map has it |
| `story.figures_moving()` | Whether a figure still slides. The orders do not wait: `while story.figures_moving() do story.delay(1) end` does |
| `story.ride_figure(id)` | Seats the player on a figure [that can be ridden](../formats/maps.md#riding-a-figure). Nothing happens when it moves or another player is on it |
| `story.leave_figure()` | Takes him off, beside it |
| `story.riding_figure()` | Whether he sits on one. The other two are done at the end of the tick: ask after a `story.delay(1)` |

In a co-op guest's game the orders are asked of the host, and the figure moves in every game when the host's answer
arrives.

### Whole view

`story.whole_view(true)` makes the camera back off until the whole map shows, in a little over half a second, and
`story.whole_view(false)` brings it back to the player. It also comes back by itself when the section ends or the map
changes, so walking always happens at the usual size. A map that fits on the screen does not change.

```lua
story.whole_view(true)
story.delay(12)
story.show_textbox("my_mod.tower.view")
story.whole_view(false)
```

### Pieces that face a place

A map in layers may have a piece that looks somewhere by a name
([`faces`](../formats/map-layers.md#pieces)): a weathercock, a sign. A story patch says where, in a table `faces` of
functions by name, beside its `sections` or alone:

```lua
return {
  script = 12,
  faces = {
    weathercock = function()
      if story.trigger(300) then
        return nil -- nothing to look at: it goes round
      end
      local day = (story.hours() - 6) // 24 -- a day that starts at six
      return day % 2 == 0 and 90 or 225 -- degrees, clockwise from the piece's first frame
    end,
  },
}
```

The game asks when the minute changes or a trigger does, so the function reads the story and the clock and changes
nothing: there is nothing to save, and the players of a co-op game see the same. It may not wait. One that fails is an
error in the log and the piece goes round. Of two patches with the same name the higher one wins.
`dwx script-warps` does not read `faces`: it names the patch and stops.

- `story.hours()` gives the whole game hours since the first day's midnight.
- `story.shows_facing(name)` tells whether the map on screen has a piece of that name: with the classic drawings, or in
  another map, it is false, and a section that talks about it can keep quiet.

## City roster

By default the prosperity counts the original's range of species numbers (`rules/original/city.yaml`). A ruleset of
a pack can count a list of residents instead, each with its own points:

```yaml
prosperity:
  mode: roster
  points_variable: 1
  residents:
    - { species: champ, points: 2 }
    - { species: "my_mod:pebble", points: 3 }
  # optional, as in the range mode
  cup_variable: 3
  no_cup_from: 23
  registration_triggers: [37, 38, 39]
```

A resident counts once `story.recruited(id)` is true (in a roster every species joins by id). The points are rebuilt
when a game starts or loads, before each save and when `story.set_recruited` changes a resident; on one of the
original's variables the sum stops at 255. The player page's City tab lists the roster, each resident by its id
(`player.city.ids`), so a pack's species shows with its own chart cell's icon and name once the chart has it.

## Reserved story state

Packs share the triggers, variables and wide registers. A pack says which ones its story uses in
`story/reserved.yaml`, with single numbers or `[first, last]` ranges (both included):

```yaml
triggers: [[717, 788], 900]
variables: [[9, 14]]
wide_registers: [[0, 3]]
```

When the session starts, two mounted packs that claim the same numbers get a warning in the log that names both packs
and the shared range. Nothing is blocked: the claim is a promise for other pack authors, not a lock.

## Resident challenges

An engine addition for the time after the ending, off unless a pack has `data/resident_challenges.yaml`. Every
midnight after the game is beaten each open pool sends out one of its residents that joined the city
(`story.recruited`); the pack's story places it and offers the fight.

```yaml
rule:
  partner_percent: 25        # each stat: the challenger's own or the partner's plus 25 %, whichever is more (max 9999)
  stages: same_or_lower      # same_or_lower (the partner's stage first, then down; none for a baby or in-training) or any
  no_items: true             # optional: the bag stays shut in the challenger's fight (default false)
pools:
  - { id: original }
  - { id: new, needs_all_recruited: true }   # closed until every resident of the pool joined
residents:
  - { id: rook, species: rook, pool: original, reward: { item: meat, bits: 300 }, riddles: [moon] }
riddles:                     # optional
  - { id: moon, prompt: riddles.moon, answers: [riddles.sun, riddles.moon_answer], correct: 2 }
```

- Each pool walks its residents once per cycle in a random order and never sends the one of the day before.
- Composed by entries like the other tables: a mod adds pools and residents or replaces them by `id`.
- Saved in the `resident_challenges` section; a save without it starts with nobody out.
- A resident with `riddles` asks one of them, picked each day, before its fight: `prompt` and `answers` are text keys
  and `correct` counts the answers from 1. `story.arm_challenge` is refused until it is answered right; the answer is
  saved with the day, and a save from before riddles has none that day.
- With `no_items` the armed fight starts without the tamer's bag, as a tournament match: no item can be thrown
  (`BattleRequest::noItems`, `game::battle::BattleSetup::noItems`); the other fights keep it.

| Function | What it does |
|---|---|
| `story.challenger(pool)` | The id of the pool's resident out today, or `nil` when there is none or it was beaten |
| `story.arm_challenge(pool)` | The next battle raises the stats of every enemy of the challenger's species by the rule |
| `story.win_challenge(pool)` | Gives the reward and sends it home for the day |
| `story.lose_challenge(pool)` | Marks it as tried; it stays out until midnight |
| `story.challenge_riddle(pool)` | The prompt text key of today's riddle, or `nil` when there is none or it was answered |
| `story.riddle_answer(pool, n)` | The text key of answer `n` (from 1), or `nil` |
| `story.solve_riddle(pool, n)` | `true` when `n` is the right answer, which lets the fight be armed |

```lua
if story.challenger("original") == "rook" then
  if story.challenge_riddle("original") then
    -- ask the prompt with its answers, then:
    if not story.solve_riddle("original", picked) then return end
  end
  story.arm_challenge("original")
  -- start the battle with the NPC, then:
  -- story.win_challenge("original") or story.lose_challenge("original")
end
```
