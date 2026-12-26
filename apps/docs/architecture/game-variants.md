# Game variants: Classic Enhanced and Folder Mode

A player picks, at each new game, between two experiences that share one engine and one set of packs:

- **Classic Enhanced**: the original game as it was (its story, rules, balance and progression) with the engine's
  technical improvements, comfort options and bug fixes.
- **Folder Mode**: the expanded game: hidden content, every species as a partner, the Ultimate to Mega step, the rare
  items and every option, the ones that change the rules included.

The mode is chosen when the new save is created. That choice replaces the old step of activating hidden content and
defines the **save type**: Classic Enhanced or Folder Mode, recorded in the save from the first file onward.

The decision and the alternatives are in [ADR 0026](../adr/0026-game-variants-as-modes.md). This page says what each
variant turns on, how it is chosen and saved, and how co-op, mods and new variants fit. It also records the module and
resource layout, the build and distribution strategy, the systems that still need refactoring and the task plan.

## What a variant is

A variant is a [game mode](../modules/game/modes.md) with a preset: a `modes/<id>/mode.yaml` manifest that names the
rulesets a new game may start with and, with its optional `options` key, the options of the options page its games
fix at one value. There is no second build, no branch of code per variant and no flag in the systems: the systems read
their [ruleset](rulesets.md) and the player's options as always, and the variant only decides which rulesets the new
game offers and which options stay at the original's value while one of its games is played.

```yaml
# packages/content/packs/game/modes/classic/mode.yaml
id: classic
name: modes.classic_name
description: modes.classic_description
ruleset: original
rulesets: [original]
order: 0
options:
  difficulty: normal
  rare_items: false
  free_exploration: false
  extra_toilets: false
  poop_cleanup: false
  choose_egg_after_lives_lost: false
```

Folder Mode (`modes/folder/mode.yaml`, order 1) admits the six rulesets of the rules screen and fixes nothing.

## Feature matrix

Everything the engine does is shared; the variants only differ in the rules a game may use.

| Area | Classic Enhanced | Folder Mode |
|---|---|---|
| Story, maps, systems (field, care, battle, evolution, tournaments, shop job...) | Shared | Shared |
| Engine and technical improvements (HD scenery, smooth motion, lighting, weather, widescreen, sound) | Yes, the player's options | Yes, the player's options |
| Comfort options (autosave, island map, minimap, quick battles, skip evolutions, bulk trades, long names, shop extras...) | Yes, the player's options | Yes, the player's options |
| Bug fixes as options (the four "fair" quirks, the art fixes, Angemon's and Whamon's story fixes) | Yes, the player's options | Yes, the player's options |
| Original bugs ([list](#original-bugs)) | Always fixed | Always fixed |
| Rules | `original` only | `original`, hidden content (`oculto`), Mega step (`oculto_mega`), every species as a partner (`todas` and its two mixes) |
| Easy difficulty | Fixed at normal | The player's option |
| Rare items in the field | Fixed off | The player's option |
| Free exploration | Fixed off | The player's option |
| Extra toilets | Fixed off | The player's option |
| Choose the egg after losing every life | Fixed off | The player's option |
| Boosted techniques ([battle](../modules/game/battle.md#boosted-techniques)) | Fixed off | The player's option |
| Card packs ([card shops](../modules/game/card_market.md#the-menu)) | Fixed off | The player's option, with the card game's pack |
| Bits of a won battle ([battle](../modules/game/battle.md)) | Fixed at x1, the original's | The player's option, x3 by default |
| Trades repeated for a profit ([inventory](../modules/game/inventory.md)) | The original's sell and merit prices, which leave them open | Closed: the ruleset's `fair_trades` prices |
| Wild evolution ([battle](../modules/game/battle.md#ruleset-extras)) | Inert (the `original` rules have no block) | The player's option, with rules that allow it |
| Online co-op | Yes (the host's variant rules the shared world) | Yes |
| Online versus | The same for both: it is not a story game | The same |

The line between the two follows the issue's split: an option that fixes the original's bugs or makes it more
comfortable without changing what the player can obtain or how hard it is belongs to both; one that changes the
balance, the progression or the content is Folder Mode's. Every feature players have today stays reachable: it is in
Folder Mode, or in both.

In short: Classic Enhanced is the original experience in everything that is gameplay — story, rules, balance and
progression — with only technical, comfort and fix improvements on top. Folder Mode is the home of everything that
changes gameplay: extra content, rule changes, balance and progression changes, and any new system or mechanic.

The extras that are not options (hidden content, Mega step, every species as a partner) are rulesets, so Classic
Enhanced leaves them out simply by not admitting those rulesets, and its new game skips the rules screen.

## Original bugs

These are bugs of the original that dwe always fixes, in both variants and with no option to bring them back. Each one
was checked against the original's code or the running original (the dw-original rig); the fixes and the collision
cells come from the dw1horizon mod (MIT, credited in [assets](../legal/assets.md#licenses)).

| Bug in the original | What dwe does | Where |
|---|---|---|
| 268 collision cells in 73 maps are wrong: open cells inside rocks, walls and furniture, pockets the player's body cannot leave, a factory exit trigger that covers only part of its edge, broken stones that stay solid | The game pack's table `field/collision_fixes.yaml` sets each cell on top of the disc's collision, only where the disc holds the value the table expects; any other value is logged and left alone; `dwx validate`'s reach audit finds the rest and proves every arrival and exit stays reachable | [game](../modules/apps/game.md#collision-fixes), `packages/game/field`, `apps/dwx` |
| Five arrivals (ogre02, koda00, mgen01, mgen04, mgen09, exit 1) stand inside the body square of a character that talks on touch, so its section starts as the player arrives | The arrival moves just clear of the square in each map's `patch.yaml` | `packages/content/packs/game/map/{ogre02,koda00,mgen01,mgen04,mgen09}` |
| The restaurant's counter (ROOM05A and ROOM05B) is drawn in front of the order cells behind it: its depth is 10657, nearer than theirs | The counter sprite's `z` moves to 1255 in each map's `patch.yaml`, so it sorts behind them | `packages/content/packs/game/map/room05a`, `room05b` |
| Curling: two stones that overlap while moving apart get no push, so the last substep reruns for ever and the game hangs | The separation loops and the reruns are capped, and a hit exchanges the stones' motion along the line between their centres | [curling](../modules/game/curling.md) |
| A scripted walk ends only in its point's cell; a point a few units from the cell's edge, like the File City steps' transport, can make every step overshoot the cell and the player turns in place for ever | A walk that would step past its point without entering the cell stops on the point, which also ends the six other stalls dw1horizon found (Freezeland, Lava Cave, Leomon's cave, Native Forest, Toy Mansion, File City) and any point of a cell; `dwx validate` warns about a mod's walk of the player to a point closer than half a step to its cell's edge | `packages/game/story`, `apps/dwx` |
| A battle's loot can land inside a wall or a pocket the player cannot reach | The drop moves to the nearest cell toward the player with room to stand | `packages/game/field` (`dropCell`) |
| Deadly Bomb is thrown straight ahead and misses an enemy that is not in line | The throw flies to where the target stands | `packages/session` (`effect_fixes`) |
| Giving the partner a Portable Potty from the item menu plays the eating clip (8) | It plays the toilet clip (10) and the item leaves the hand at once | `apps/game` (feeding scene) |
| The Bonus Try slot machine moves the third reel one or two cells past a triple in rounds with no assist (half of them) and past a third jackpot symbol in rounds with the matching assist | The third reel stops where the player pressed; the assists that complete a pair stay | `packages/game/gym` (`SlotMachine`) |
| A scripted slide (entity_move_to) whose whole-unit step rounds to 0 on an axis never ends when that axis is short of its point on the way up, and the script waits for ever (Meteormon leaving, Devimon's exit) | A zero step is there at once. An exact half turn, which also never ended in the original (`rotateEntity`), already picks a way in dwe | `packages/game/story` (`script_motion`) |
| A partner's scripted walk has no time limit: if it never reaches its point's cell the script waits for ever | After 600 of the original's frames (30 seconds) the partner is put on its point and the walk ends | `packages/game/story` (`script_motion`) |
| Toy Mansion's left guard (script 144, section 7) has no battle: touching it repeats its line for ever and the player cannot move | It fights like the other guards | `story/patches/toy_mansion_guard_144.lua` |
| The Back Dimension's second blue flame guard (script 186, section 8) joins the city without the battle the other three start | It fights first, like the others | `story/patches/back_dimension_blue_flame_186.lua` |
| The food vending machine (script 9, section 0x51) takes its bits before it gives the item, so with 99 in the bag it kept charging and gave nothing | The item is given first and the bits are taken only when the bag took it; a full bag shows «too many things» and keeps the bits | `story/patches/vending_machine_009.lua` |
| A story fight started while the game did not know whom the player talked to (a reload or a scene change cleared it) found no enemy and was taken for a flight: the battle never began and the player was sent back | The fight takes the NPC whose section issued it; with no enemy at all the section ends where it stands, with a logged error and no flight | `StoryBattles`, `story_battle_tests.cpp` |
| The Ice Sanctuary's white force and the Grey Lord's Mansion gate let in only a partner of one attribute, even after their guardian (Angemon, trigger 220; Myotismon, trigger 266) lives in the city; with every species a partner that shuts players out for nothing | Once the guardian joined, any partner goes through | `story/patches/attribute_door_088.lua`, `attribute_door_035.lua` |
| The Drill Tunnel's dirt pile (tunn05): its cells stay blocked once the pile is too small to draw (an invisible wall until the next map), and since its size is never saved, a reload after the digging is done shows the full pile again | The field opens the pile's cells to the map's own values when the pile is under size 6 (`Field::openCells`), and once variable 18 reaches 10 the entry takes the pile away first (routine 263) | `apps/game` (`field_story_props`), `story/patches/dirt_pile_029.lua` |
| Loading or waking held a due evolution | `partner_impl.c: tickConditions` returned before the evolution checks during the protected hour after loading or waking (`IMMORTAL_HOUR == HOUR`), so a partner due to evolve waited up to an hour after every load | Fixed: that hour still guards against death and sickness, but a due evolution happens at once (`EvolutionAdapter::tick`) |
| The battle's end box stood still until a press | `battle_hud.c: BTL_tickBattleEndText` typed two letters of a drop, an injury or a learned technique and then waited for confirm or cancel with no prompt, so the box looked frozen | Fixed in the battle screen: the text types on by itself and after each row's wait, a press only hurries it, and a confirm prompt shows while it waits (`ui/battle/`, see [battle](../modules/game/battle.md)) |
| A fighter back up from a squash keeps the tired stance | The squash shows the weak (tired) stance whatever the HP, and `btl.c: handleBattleIdle` keeps whichever stance is on show, so a healthy fighter stayed tired until its next action | Fixed: once restored, a fighter takes the stance its HP calls for (`updateShownClip`) |

The first partner starting with less lifetime than later partners is the original's data, not a bug, and stays as it
is.

## Choosing a variant

**Design requirement:** the mode selector replaces the old "activate hidden content" step of new-save creation. The
player chooses the mode when the new save file is created, and that single choice defines the save type: Classic
Enhanced or Folder Mode. Hidden content is not a separate switch; it is part of Folder Mode's rulesets. The mode is
written to the new save at once and cannot be changed later, so every save always plays the variant it was created
with.

The new game asks the mode first, with the list every skin already draws (`ui/new_game_mode`): Classic Enhanced first,
then Folder Mode, each with a line that says what it is. Classic Enhanced starts right away with the original's rules,
which have no hidden content. Folder Mode is the expanded save; its ruleset list, where it is still shown, only picks
which Folder Mode ruleset the save starts with. In the intended flow it never asks whether hidden content is on: the
mode has already decided that. The current `ui/new_game_rules` still carries the legacy hidden-content rows; folding
them into the mode choice is [task 10](#task-plan). Back from either list returns to the slot list.

The variant belongs to the save, not to the player or the installation, so the launcher does not choose it: one build,
one download, one set of packs, and each playthrough carries its own variant. A new game the command line starts
without the title (`--ruleset`, the test routes that skip the menus) plays Folder Mode, which fixes nothing.

## Fixed options while playing

When a game of a mode with `options` starts, the game (`apps/game/src/mode_options.hpp`, `ModeOptions`):

- applies those values instead of the player's own: `PlaySession::playSettings()` is the player's settings with the
  mode's values on top, read through the settings file's own parser, since its keys are the options' names;
- publishes them over the player's values, with `options.locked.<option>` set and the mode's name key in
  `options.variant`; the [UI API](../modding/ui-api.md) answers them with `options.locked(name)` and
  `options.variant()`, and `options.set` refuses a fixed option; a fixed value reaches the UI as the option's own
  kind (`true` and `false` as booleans, a whole number as a number, anything else as text);
- refuses any command that would change one (the value is published again);
- when the game ends, publishes back what the UI showed before, so the title's options page shows the player's own
  values again.

The player's settings file never changes: a player who turned the easy difficulty on finds it on in their next Folder
Mode game. The options page groups the fixed rows last in their tab, greyed and without arrows, with the tag "Fixed in
Classic Enhanced" and a help line that says where it can be changed. At the title nothing is fixed.

A mode may only fix the options a game applies from its own settings: the difficulty, the rare items, free
exploration, the extra toilets, the egg after losing every life, the four "fair" quirks, the generous talk range, the
quick battle start, skipping evolutions, a cancel that closes a choice, Angemon's and Whamon's story fixes, the shop
job's mode, the co-op difficulty, the boosted techniques, the card packs, the poop cleanup, the weather effects, the
bits from battles, the fair trades (`fair_trades`, with no row in the options) and the need bubble's style (`FixableOptions`). A pin on another option, or with a value the setting cannot
take, is left out with its reason in the log, and the others stay.

## Classic or Retail

Where the game has the original's version of something and a renewed one, the player picks each one's side. The rows
are the style group at the top of the Game tab of the options page (`ui/api/option_list/game_style.lua`):

| Row | Setting | Classic | Retail | Default |
|---|---|---|---|---|
| Island maps | `map_art` | the original's backgrounds | those of the `map_art` packs, map by map | Classic, until every map has new art |
| Item icons | `item_art` | the original's | the renewed ones, in the skins that have them | Retail |
| Island sounds | `island_nature` | the original's maps without nature sound | with [it](../modules/game/ambience.md) | Retail |
| Weather effects | `weather_effects` | off | on | on |
| Card packs | `card_shop` | off | on | on |
| Boosted techniques | `boosted_techniques` | off | on | on |
| Poop cleanup | `poop_cleanup` | off | on | on |
| Shop job | `shop_job_mode` | original | improved | improved |
| Battle bits | `battle_bits` | x1 | x3 | x3 |
| Roaming rares | `roaming_rare_chance` | 3% | 10% | 10% |

- **Style**, the row above them, puts the whole group on one side. It is worked out from the rows each time
  (`options.style`), as the graphics preset is, and never saved: when they do not all match it says Custom.
- A row is there only when it has something to switch: no `map_art` pack, no row for the maps; no card game, no row for
  the packs; a skin that already draws the original's icons, no row for the icons.
- Beside the list, a small picture per side shows the row's two versions; the map is never loaded for it. A row with
  nothing to show has its help there.
- Classic Enhanced locks no more rows than those of its `mode.yaml`. In its games they are at the original's value,
  and the rest of the group stays the player's.
- What an expansion adds to the original's maps (a way in, a character) stays closed while the rows that change the
  rules are all on the classic side ([additions](../modding/story.md#additions-to-the-original-s-maps)).
- The player's other choices never move: a settings file from before the styles keeps every value it had, and its owner
  is told once, over the title, that the styles exist (`styles_told`, `StyleNotice`).

### An art style as a pack

A pack with `style: map_art` in its `pack.yaml` has the new backgrounds of the maps it covers, under the same ids as
the base's (`map/<id>/background_day.png` and its dusk and night), at any whole-number scale. The packs' index keeps
its files apart: nothing else sees them, and they never replace the base's images.

- A map is renewed whole or not at all: with a time of day missing, or the times at different scales, the map keeps
  the original's look and the log says why. A map no pack covers is the original's.
- Instead of the backgrounds, or over them, a map may bring [layers](../formats/map-layers.md): `map/<id>/layers.yaml`
  and its `layers` folder. They are drawn only with this style, and the original's look keeps its background and its
  sprites. A map the base gives one light all day follows the clock while its layers bring other hours; the weather and
  the rules still go by the base.
- An image of a normal pack or of the player ([custom images](../guides/custom-images.md)) goes over both styles.
- The choice is read as a map is entered: the one on screen keeps its look until the player leaves it.
- The scaled pictures the game keeps on disk are named by their content, so each style has its own.
- `dwx validate` checks that such a pack has only backgrounds and layers, that each map has every time of day the base
  has, and that they are the base's size times one whole number: a collision, an exit or an event in it is an error. It
  also lists the moving and hidden sprites each cover leaves out.

### In co-op

What only looks different (the maps, the item icons) is each player's own. The rows that change the game follow the
host: the lobby carries their values (`Lobby.options`, since version 26 of the protocol) and the guest's options page
shows them fixed, with the tag "The host decides" (`options.follows_host`). A change the host makes while a guest is
already playing reaches that guest the next time it joins.

## Saves

- The mode and the save type are decided in the same step as the new save's creation. The mode selector replaces the
  old "activate hidden content" question: choosing Classic Enhanced or Folder Mode writes that id to the first save,
  and no later step asks to activate hidden content or switches an existing save's type.
- The session saves the mode in its `mode` section (`id`), as before. A save from before the variants recorded
  `original`, the only mode there was, which fixed nothing: it loads as Folder Mode (`game::modes::currentModeId`), so
  it keeps every option and ruleset it had. A save with no `mode` section loads the same way.
- Save format 4 adds `mode` to the header's summary, so the slot list names each save's variant without reading its
  sections. The migration from format 3 leaves it empty, which the slot list reads as Folder Mode, and the next save
  fills it ([save files](save.md)).
- A save always plays its own variant: there is no way to load a Folder Mode game as Classic Enhanced, or the other way
  round, so the two cannot be mixed by accident. The slot list shows the variant next to each save (after the date in
  the modern layout, after the partner in the summary box of the original layout).
- A save whose mode no pack has any more (a mod's mode, its mod left out) loads with no option fixed, with a warning
  in the log.

## Co-op

A co-op guest plays the host's save, so the guest's game has the host's mode: the host's variant rules the shared
world, and the guest's options page shows the same fixed rows. One row is the guest's own: the egg choice after the
last life (`choose_egg_after_lives_lost`) concerns only its partner, so it follows the variant of the save the guest
brought, as in its own game (`ModeOptions::follow`, #451). When the save the guest brought plays the other
variant, nothing is mixed silently: the guest's start notice says the world plays another variant, and the host hears
which player brought it. Both sides compare the saves they already exchange, so the protocol does not change. The
guest's partner and bag go home to its save only when its variant takes everything the host's can give
(`game::modes::takesProgressFrom`: the same mode, or one that fixes nothing and admits every ruleset of the host's).
A Folder Mode guest in a Classic Enhanced world takes its progress home; a Classic Enhanced guest in a Folder Mode
world takes nothing home, and its notice says its save stays as it was, so a Classic Enhanced save never holds what
Folder Mode's rules made. The room list does not name the host's variant yet: that needs the room directory to carry
it (follow-ups). The issue placed multiplayer in Folder Mode; co-op stays
in both variants instead, since it changes no rule of a single game, and taking it from Classic Enhanced would take a
feature from its players. The co-op difficulty (helpers make battles harder) is an option of both.

## Mods and content packs

- The base pack (what `dwx` extracts from the disc) and the game pack are shared by both variants. Content only Folder
  Mode uses comes as rulesets or ruleset sections that only Folder Mode admits (the hidden content, the Mega step, every
  species as a partner, the rare items' `rare_items` section), so there is no second copy of any asset.
- A mod adds a variant with its own `modes/<id>/mode.yaml`: its rulesets and the options it fixes. It replaces one of
  the game's by giving the same folder (`modes/folder/mode.yaml`), like any asset, for example to admit its own
  ruleset in Folder Mode.
- A mod that changes the story or the balance for every game still applies to both variants, as packs are mounted for
  the whole game. Such a mod should ship its rules as a ruleset that only its mode, or Folder Mode, admits.

## Adding a variant

A new variant is a new `mode.yaml` with its rulesets, its fixed options and its two texts (`localization/<language>/`),
nothing else: the list, the save, the slot list and the options page follow. The list shows the first six modes.

## Module and resource layout

The variant logic is deliberately thin: it lives at the edges of the game, not in the systems that play it.

| Layer | Where | What it owns |
|---|---|---|
| Rules and data | `packages/content/packs/game/modes/<id>/mode.yaml`, `packages/content/schemas/mode.schema.json` | Which rulesets a mode admits, its default ruleset, its position in the list and its fixed options. No code per mode |
| Mode catalog | `packages/game/modes` (`ModeCatalog`, `parseGameMode`) | Reads and validates manifests, checks that every ruleset exists and sorts the list. A broken mode is skipped and logged |
| New game | `apps/game` (`title_screen`, `NewGameModes`) | Asks the mode at new-save creation: that choice defines the save type and replaces hidden-content activation; the legacy rules screen still needs to be folded into it (task 10) |
| Play session | `apps/game` (`PlaySession`, `ModeOptions`) | Applies the mode's pins over the player's settings, publishes them as locked, refuses changes and restores the player's values on exit |
| Saves | `packages/session`, `packages/game/save` | Writes the mode in the `mode` section and in the format-4 summary; migrates older files. `save` knows no variant names |
| Co-op | `apps/game` (`coop/`, `online/rooms/`) | Compares the guest's save with the host's mode and decides which progress may go home |
| Systems | `packages/game/*` (field, care, battle, evolution, story, shop...) and `packages/engine/*` | Read their ruleset and their settings as always; they never ask which variant is active |

Content is organized by what it is, not by variant:

```text
packages/content/packs/game/
├─ modes/classic/mode.yaml      # original only, five pinned options
├─ modes/folder/mode.yaml       # six rulesets, no pins
├─ rules/original/...           # shared rules, including the approved deviations
├─ rules/oculto/...             # Folder Mode's hidden content
├─ rules/oculto_mega/...        # Folder Mode's Mega step
├─ rules/todas*/...             # Folder Mode's every-species rulesets
└─ save/settings.yaml           # shared slots; autosave is a ruleset's rule
```

The base pack extracted by `dwx` and the rest of the game's assets are shared. A pack higher in the
[stack](vfs.md) can replace a mode manifest or add a ruleset; because the stack composes tables entry by entry, two
variants do not need two copies of a table. An exclusive resource is one that only a Folder Mode ruleset references,
not a duplicate folder.

## Build and distribution

There is one binary, one set of packs and one download. The variant is data inside the game pack and an id inside each
save, not a build target, a launcher setting or an install-time choice
([ADR 0026](../adr/0026-game-variants-as-modes.md)).

- **Build:** the same CMake targets and presets produce the game for every platform. There is no compilation flag,
  preprocessor symbol or variant-specific target: adding a mode does not rebuild the systems.
- **Content:** the `base`, `game`, remaster and translation packs are mounted for both variants. Folder Mode's extra
  rulesets are additional data, not a second copy of the base pack. A mod ships its `modes/<id>/mode.yaml` and its
  rulesets in its own pack.
- **Install and update:** the [launcher](../modules/apps/launcher.md#publishing-a-release) publishes one artifact for
  every merge into `main` (Testing) and promotes the tested one to Stable. Both variants are updated together; they
  have no independent version numbers. Pack `version` and `dependencies`, together with `dwx validate`, keep a mod's
  ruleset and the manifest that uses it in step.
- **Visual identity:** the new-game list names and describes each variant, the slot list shows the variant from the
  save's summary, the options page marks pinned rows as fixed in the active variant, and mods and skins read
  `options.variant()`. There is no different icon or executable.
- **Independent distribution:** it is not needed today and is deliberately not built. If a variant ever needs its own
  release cadence, the seam is its mode manifest and the packs it names: ship those separately and mount them on the
  same binary. No game code is copied or forked.

## Systems that need refactoring

The first version met the design's goals without changing the systems. The limits below are where a third variant or
an expansion would be felt; they are ordered by dependency.

| # | Current system | Limit | Refactor |
|---|---|---|---|
| 1 | `FixableOptions` and `ModeOptions::withPins` (`apps/game/src/mode_options.hpp`) | The options a mode may pin are a C++ array and their values are checked with a YAML round-trip through the settings parser; a new fixable option needs code | Give each setting its own fixability and value-domain metadata (schema or declaration) and validate pins once against it. The mode manifest stays the only description of a variant |
| 2 | Pack manifest (`packages/content/schemas/pack.schema.json`) | A pack cannot declare which modes it plays in, so an expansion aimed at Folder Mode is still mounted in a Classic Enhanced game | Add an optional mode compatibility list to `pack.yaml`, resolve it with the pack's `dependencies` and hide a pack whose modes do not include the save's variant |
| 3 | Room directory and co-op lobby (`apps/game/src/online/rooms/`) | The host's variant is only known from the save after joining, so the room list cannot show it | Carry the mode id in the room's directory entry and in the join request, and check compatibility before joining. This is a protocol change ([co-op](multiplayer.md)) |
| 4 | `currentModeId` and `ModeNotMounted` (`packages/game/modes`, `apps/game/src/play/session/PlaySettings.cpp`) | A missing, legacy or now-unmounted mode silently becomes Folder Mode with no options fixed: right for old saves, indistinguishable from a typo or a removed mod | Log the reason for the fallback and offer a one-way Classic Enhanced → Folder Mode conversion on the slot list; keep the load itself permissive |
| 5 | `ShownModes` (`apps/game/src/new_game_mode.hpp`) and the command line | The list shows only the first six modes and there is no `--mode` switch: enough for two, not for a catalog of variants | Paginate the list and add `--mode` for routes and tests, keeping Folder Mode as the default when the title is skipped |
| 6 | Graphics and interface options (`packages/field_scene/src/GraphicsOptions.hpp` and the skins) | They are applied outside a game's settings, so a mode cannot pin them | Put their values under the same option metadata as the game's options, then allow pins when the manifest's value domain covers them |
| 7 | Mode manifest (`GameMode`) and session mounting | A mode chooses rulesets and pins, not which systems run: an arena still mounts the story's field and care systems (#118) | Extend the manifest with the systems a game activates and have the session mount that set. Keep the key optional so today's modes do not change |
| 8 | New-game rules screen (`ui/new_game_rules`) | It still asks to activate hidden content after the mode has been chosen, so the mode selector does not yet replace that step | Fold hidden-content activation into the mode choice; keep at most the Folder Mode ruleset pick, and write the chosen mode to the first save |

## Migration from the old architecture

Before variants the game had one implicit mode (`original`): the title went straight to the rules screen, options were
global to the player and a save only carried `ruleset`. The migration was done in layers, so old games keep playing.

| Step | Then | Now | Compatibility rule |
|---|---|---|---|
| Identify the variant | No id in the save; `original` was the only mode | The session writes the mode id in its `mode` section, which the save already had | An empty or `original` id loads as Folder Mode (`currentModeId`) and keeps the game's rulesets and options |
| Name it in the slot list | The summary had no variant | Save format 4 adds `summary.mode` | 3 → 4 fills it empty; the slot list reads empty as Folder Mode and the next save writes it |
| Keep the player's settings | Options changed globally | `ModeOptions` overlays pins for the length of a game and never writes the settings file | The player's own choices come back when the game ends; a new Folder Mode game sees them |
| Separate rules from comfort | One mixed options page | The mode manifest only pins balance, progression and content options; bug fixes and comfort options stay in both | Every feature remains reachable in at least one variant |
| Replace hidden-content activation | A new game asked whether hidden content was on | The new-save mode selector defines the save type; hidden content comes from Folder Mode's rulesets | The legacy rules screen is kept only until task 10, never as a way to switch an existing save's type |
| Add new variants | A new game meant a new build or a new branch | A new `mode.yaml` plus its two localization keys | No code is duplicated: the catalog, save, slot list and options page follow the data |

The chains are forward only: a current game reads old saves, but an older game does not read a format-4 save or a
section it does not know ([save files](save.md#versions-and-migrations)). A player who returns to an old build needs
the newer one again, not a downgraded save.

## Task plan

The work is split so that each step can be reviewed and released on its own. The first four steps are in the current
code; the rest are the open follow-ups, mapped to the refactors above.

| # | Task | Deliverable | Status |
|---|---|---|---|
| 1 | Define the two experiences and their boundary | This page, the feature matrix and [ADR 0026](../adr/0026-game-variants-as-modes.md) | Done |
| 2 | Shared mode infrastructure | `mode.schema.json` with `options`, catalog validation, new-game mode list, per-game mode id | Done |
| 3 | Classic Enhanced preset and pinned options | `modes/classic/mode.yaml`, `ModeOptions`, locked rows in the options page, `--ruleset` routes | Done |
| 4 | Saves and co-op safety | Format 4 summary, legacy mapping, slot label, host's variant in co-op, one-way progress rule | Done |
| 5 | Harden option pins (refactor 1) | Option metadata, pins validated in one place, a mod can pin a new option without a code change | Open |
| 6 | Mode-aware packs (refactor 2) | `pack.yaml` compatibility list and validation at mount; expansions cannot leak into Classic Enhanced | Open |
| 7 | Announce the variant before joining (refactor 3) | Mode id in the room directory and join request, with protocol tests | Open |
| 8 | Slot conversion and save diagnostics (refactor 4) | One-way Classic Enhanced → Folder Mode action that copies the save, with an explicit fallback reason in the log | Open |
| 9 | Scale the mode list and tooling (refactors 5–7) | Pagination, `--mode` (done: it starts a mode, and `entry` lets one start at its own screen), system activation in the manifest, pin support for graphics and interface options | Open |
| 10 | Mode selector defines the save type (refactor 8) | New-save mode choice replaces `ui/new_game_rules` hidden-content activation; the chosen mode is written to the first save and no later step asks to activate hidden content | Open |

Task 5 unblocks mods that add variants; tasks 6 and 7 are independent of each other; task 8 can ship once the
conversion rules are agreed. Task 10 closes the gap between the current rules screen and this page's required new-save
flow. Every task keeps the two rules of this design: systems stay variant-agnostic and a save always plays the variant
it was started with.
