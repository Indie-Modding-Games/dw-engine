# Rulesets

The game rules are data ([ADR 0010](../adr/0010-own-rules-with-rulesets.md)): a ruleset gathers the numbers and the
choice of strategies for each system, and lives in a content package. The first one, `original`, reproduces the
original game ([ADR 0022](../adr/0022-first-ruleset-faithful-to-the-original.md)). This document describes the
format, where the code that reads it is and how each system uses it.

## Where it is

| What | Where |
|---|---|
| Code | [`packages/engine/ruleset`](../modules/engine/ruleset.md) (`dwe::ruleset`), services layer |
| `original` ruleset | [`packages/content/packs/game/rules/original/`](https://github.com/Indie-Modding-Games/dw-engine/tree/main/packages/content/packs/game/rules/original) |
| Schemas | `packages/content/schemas/ruleset.schema.json` (manifest) and `ruleset_<section>.schema.json` (one per section) |
| Schema rules | `schemas:` of [`packages/content/packs/game/pack.yaml`](https://github.com/Indie-Modding-Games/dw-engine/blob/main/packages/content/packs/game/pack.yaml) |

**Why a services module and not `packages/game/ruleset`.** All the game's systems (partner, battle, inventory, saving)
read their section of the ruleset, and rule 4 of the [dependency rules](dependency-rules.md) forbids the modules in
`packages/game/` from using each other. The ruleset core knows nothing about care or battle: it only reads YAML,
follows `extends`, counts revisions and creates strategies by name. That is a service, like `script` or `ui`, and the
modules in `packages/game/` can already use services. No exception to the rules is needed. The game clock lives in
the same module because the partner, battle, the field and the autotest share it, and its section is part of the
ruleset.

## Format

A ruleset is a `rules/<id>/` folder of a package:

```
rules/original/
├─ ruleset.yaml      manifest
├─ clock.yaml        one section per file
├─ care.yaml
└─ *.lua             strategies in Lua (later)
```

### Manifest

```yaml
id: original                 # the folder's name
name: "Original"             # one text, or one per language (see below)
version: 0.1.0
description:                 # optional
  en: "The original game's rules..."
  es: "Las reglas del juego original..."
extends: original            # optional: another ruleset it starts from
tables:                      # the tables it uses, by role; asset ids from the packages
  digimon: data/digimon
  raise: data/raise
sections: [clock, care]      # the sections this ruleset defines
sections_from:               # optional: sections it takes from another ruleset folder
  all_species: todas
scripts: [evolution.lua]     # optional: Lua files in the folder
```

- **Ids and names:** lowercase letters, digits and `_`. The id has to match the folder.
- **Name and description:** text for players and designers. Each is one text for every language, or a mapping of
  language codes (`en`, `es`, `pt_br`) to texts that has `en`: a language the mapping does not have shows the English
  text. The engine's rulesets give both English and Spanish. Logs and the tuning panel show the English one.
- **Tables:** the per-Digimon, per-technique or per-item tables are not copied into the ruleset. The ruleset says
  which table from the packages fills each role; `original` uses those from the base package that `dwx` extracts, and
  another ruleset can bring its own in its package. Each table has to exist when loading. `dwx validate` checks a
  ruleset's ids (`entryReference`) against the default id table of their role (`data/items`, `data/moves`,
  `data/maps`), not against the one the ruleset puts in its place; the session checks that one when loading.
- **Sections:** each one is `rules/<id>/<section>.yaml` and has its `ruleset_<section>` schema, with its rule in
  `schemas:` of the `pack.yaml` (`ruleset_care: [rules/*/care]`). Whoever adds a section adds both.
- **`sections_from`:** section → ruleset whose `rules/<ruleset>/<section>.yaml` is read as its own, without being in
  its `extends` chain. This way `todas_oculto` (which extends `oculto`) shares the `todas` file without copying it. It
  follows the `extends` rule: if a ruleset in the chain names the same section, the nearest one wins.

### `extends`

A ruleset can start from another and change only a part: its sections **replace whole** those of the other, its
tables replace those of the same role, and its scripts are added. What it does not define comes from the other. This
way each section file is complete and is validated on its own with its schema. The chain is followed up to 8
rulesets, and a cycle is an error.

```yaml
# rules/dificil/ruleset.yaml
id: dificil
name: { en: "Hard", es: "Difícil" }
version: 0.1.0
extends: original
sections: [care]             # its care.yaml replaces original's; the clock and the tables are original's
```

### Patches: `section_patches` and `table_patches`

A ruleset can change part of a section or a few entries of a table instead of copying them, so later changes to the
rest still reach it:

```yaml
# rules/hard_mode/ruleset.yaml
id: hard_mode
extends: original
sections: []
section_patches: [gym]          # rules/hard_mode/section_patches/gym.yaml
table_patches: [moves, items]   # rules/hard_mode/table_patches/moves.yaml, items.yaml
```

- **Section patches** go over the section the `extends` chain gives (a ruleset of the chain has to define it, and the
  same manifest cannot list it in `sections` too). A mapping keeps its keys in place with the patch's values and adds
  new keys at the end; a list of mappings that all carry the same key (`id`, else `map`, else `item`, unique in the
  section) changes its items by that key and adds the new ones at the end; any other value is replaced whole. The
  result is checked like the section itself. Along the chain, a section a ruleset defines whole starts over and each
  nearer patch goes on top. The tuning panel does not save a patched section to a file.
- **Table patches** change entries of the tables of moves, items, item effects, species (`digimon`) and raising
  (`raise`), only while that ruleset plays. Each file has the table's own sections with rows that name an entry by its
  key (`id`, or `item` in `item_effects`) and the fields to change, merged as above; an entry the table does not have,
  a row without the key or a row that changes `index` is an error. Every ruleset of the chain applies its patches,
  farthest first, after the packs compose the table and before `species_extra`.

```yaml
# rules/hard_mode/table_patches/moves.yaml
moves:
- id: fire_tower
  learn_chances: [30, 20, 15]
```

`dwx validate` checks the patch files with the schemas `ruleset_section_patch` and `ruleset_table_patch` (their shape
only); the merged section and the patched table are checked when the game loads the ruleset.

### Per-species patches

`extends` replaces whole tables, and a whole evolution or raising table is disc data that cannot be uploaded to the
repository. A ruleset that adds partners (the [hidden content](../modules/game/evolution.md#hidden-content)) says
only what it adds in the `species_extra` section (schema `ruleset_species_extra`), by species id, and
`dwe::ruleset::loadPatched{Digimon,Raise,Evolution}Table`
(`packages/engine/ruleset/src/SpeciesExtra.hpp`) applies it on top of the tables the ruleset names:

| Field | What it does |
|---|---|
| `requirement` | Its requirements row (`EVOLUTION_REQS` format: minimum stats, errors, weight ± 5, an extra) |
| `gate` | What has to be met before scoring: `triggers` (story triggers), `hours` (`from`/`to`, time of day; wraps around midnight if `to < from`) and `cup` (cup number in `data/tournaments`, won at some point: the trigger 15 + cup that the tournaments set; open where there are no tournaments) |
| `evolves_from` | Forms that evolve into it: it takes the first free slot of `to` after each one's last destination, and the row grows if none are left |
| `evolves_to` | Its own destinations, if it has no paths row |
| `stats_gains` | Its stats reference row (`EVOLUTION_STATS_GAINS`), or `{copy: <id>}` to take another species' |
| `raise` | Raising row copied from another species (`copy`) with changed values (food, weight, energy and its threshold, hunger hours) |
| `moves` | Techniques in the empty slots of its species row; or `{copy: id}`, another species' whole row (the disc's), before those slots: the form whose [partner clips](../modules/engine/animation.md#partner-clips) come from that species plays the technique clip of the same slot |
| `level` | Its level in its species row (1 Fresh to 5 Ultimate), for a species that the table leaves at 0 |
| `partner_type`, `partner_moves`, `effect_type` | The type it fights with as a partner, partner-only technique values (`power`, `iframes`) and the species whose effects its techniques use |
| `clips`, `field_scale` | Original clips it lacks or has as a still pose → the one that plays in their place, and its size in the field and in battle (the partner fights with its radius and height at that size) |
| `chart` | Its tree cell: `x`, `y` (tree pixels; outside its box's grid, or in an occupied slot, it goes to that box's first free slot, on the next page if the box is full), `icon` (another species' cell) and `palette` |
| `trait` | The id of a trait of the ruleset's [`traits` section](#traits-traits) the species has; a species patch that names a trait the section lacks is an error. In `all_species` an entry with only `trait` is no fallback destination, and it also gives its trait to a species another section patches |

An id that the table does not have, or a `copy` of a species without a row, is an error when loading. The paths rows
have the disc's 5 source slots and 6 destination slots, and a patch lengthens them instead of failing. The
`mega_step` section (schema `ruleset_mega_step`) is read alongside it with `readSpeciesExtra`: `check_hours`,
`lifetime_hours`, `tamer_level_chance`, the `mega` list and an optional `species` whose entries replace, field by
field, those of `species_extra`. Both are normal sections, so they follow the `extends` rule: a ruleset that names
`species_extra` replaces the whole file of the one it extends.

The `all_species` section (schema `ruleset_all_species`, from `todas` and shared by `todas_oculto` and
`todas_oculto_mega` with `sections_from`) is the one for [all species as partners](../modules/game/extra-evolutions.md):
a `species` with the `species_extra` format and a `wake_up` list with that of `specials.wake_up` in `evolution.yaml`,
which is added after the original's. `readSpeciesExtra` reads it last: a species that `species_extra` or `mega_step`
already patches keeps that patch. Its destinations are fallbacks (`SpeciesPatch::yields`): the selection only looks
at them when no destination of the original passes.

`species_extra` can also carry `extra_prizes`, with the `tournament.yaml` format (`{cup, item, amount}` or
`{cup, money}`, by number): `TournamentAdapter` adds them to those of the tournaments section, so a ruleset that
extends another gives cup prizes without copying its whole `tournament.yaml`.

The optional `rare_items` section (schema `ruleset_rare_items`, in `oculto` and `oculto_mega`) says where the
[rare evolution items](../modules/game/evolution.md#rare-evolution-items) can appear: `chance_percent` per
spot, `pool` (item ids, those of the package with its `game:`) and `maps.<id>` with their `spots` (`[x, y]` of a
tile) and an optional `unless_trigger`. `FieldItemsAdapter` reads it with `readRareItemRules`; a ruleset without it
has no rare items, and it is only used with the "Rare items" setting on. Adding a map is adding an entry to `maps`.

The optional `earned_evolutions` section (schema `ruleset_earned_evolutions`, in no base ruleset) lists
[earned evolutions](../modules/game/evolution.md#earned-evolutions): `evolutions`, each with `on` (`lost_life`),
`chance_percent`, `to` and an optional `from`. `EvolutionAdapter` reads it with `readEarnedEvolutions`; a ruleset
without it changes nothing.

The optional `partner_rewind` section (schema `ruleset_partner_rewind`, in no base ruleset) turns on the save machine's
[Devolve and rite of return](../modules/apps/game.md#devolve-and-the-rite-of-return): `devolve`,
`devolve_needs_new_game_plus`, `rite_from_level`, `keepsake`, `keepsake_happiness` and `intro` (text keys shown the
first time the machine offers an extra). `PartnerRewind` reads it with
`readPartnerRewindRules`.

The `daily_pickups` section (schema `ruleset_daily_pickups`, on in the `original` ruleset and so in every base one) turns on the
[daily ground pickups](../modules/apps/game.md#daily-ground-pickups): `once_per_day` for the map scripts' items and
`maps.<id>` with spots a pack adds (`cell`, `item`). `DailyPickups` reads it with `readDailyPickupRules`.

### Battle additions: `specialties` and `battle_extras`

Two optional sections a pack's ruleset lists to change battle without copying `battle.yaml`: `specialties` (schema
`ruleset_specialties`) adds specialties after the base seven, with their names, icons, technique rows and affinity
factors, and `battle_extras` (schema `ruleset_battle_extras`) turns on critical hits, a least stat gain per win, a
percent of the bits a win gives, stats past 999 and enemy move variety. A ruleset without them plays the original's battle. Both are read on top of the
battle section (`game::battle::applyRulesetAdditions`) and `specialties` also by the evolution rules; the fields are in
[the battle module](../modules/game/battle.md#pack-additions).

### Traits: `traits`

The optional `traits` section (schema `ruleset_traits`, in no base ruleset) defines species traits, and a species
patch gives one to a species with `trait: <id>` (`species_extra`, `mega_step` or `all_species`). Each trait has an
`id`, an optional `until_level` (1 baby to 6 mega: in force only while the partner's level is at most that) and its
`effects`; every percentage is a signed change (`-10` is ten percent less) rounded to the nearest:

```yaml
# rules/<id>/traits.yaml
traits:
  - id: sturdy
    effects: {damage_taken_percent: -10, sickness_chance_percent: -20}
  - id: quick_eater
    until_level: 3
    effects: {food_fill_percent: 25}
```

| Effect | What it changes |
|---|---|
| `food_fill_percent` | How much food fills it |
| `training_tiredness_percent` | The tiredness a training session gives |
| `sickness_chance_percent` | The hourly sickness roll and the chance of falling sick from bad food |
| `injury_chance_percent` | The injury roll after a battle |
| `sleep_later_hours` | It gets sleepy that many hours later and wakes at the same hour (at most its hours asleep minus one) |
| `learn_roll_bonus` | Points added to the roll of learning a technique in battle (only for techniques it can learn at all) |
| `toilet_interval_percent` | The time between toilet needs |
| `happiness_loss_percent` | The happiness care events take away (scolding, sickness, tiredness, a missed nap...) |
| `low_hp_damage_percent` + `low_hp_below_percent` | A damage rise while its HP is below that share of its max (the two go together) |
| `first_hit_damage_percent` | A damage rise on its first technique that lands in each battle |
| `critical_chance_percent` | Replaces its critical chance where `battle_extras` turns criticals on |
| `versus_damage_percent` | A damage rise in versus battles |
| `status_chance_percent` | The chance of its techniques' statuses, except poison |
| `melee_damage_percent`, `ranged_damage_percent`, `area_damage_percent` | A damage rise for techniques of that range |
| `damage_taken_percent` | The damage it takes, after the damage floor |
| `status_duration_percent` | How long stun and flattening last on it (at least one frame) |
| `status_immunity` | A list of statuses that never land on it: `poison`, `confusion`, `stun`, `flatten` |
| `mp_cost_percent` | Its techniques' MP cost, rounded and never below 1 |
| `enemy_accuracy_points` | Points added to the enemies' hit chance against it (the original damage formula) |

The traits in force are those of the forms of the partner's current life (a devolution drops the later ones), each
once, while their `until_level` holds; their effects add up (the highest `critical_chance_percent` wins, the
immunities join). A new egg starts with none. They are not saved: the partner works them out again on evolving,
hatching, being reborn, devolving and loading, so an old save loads with the traits of the forms its lineage lists.
Damage rises add up and apply before the damage floor and cap; finishers and Counter are never changed. A versus
fighter (local and online) and a co-op visitor have only the trait of their own current species, from the species id
and the ruleset alone, so both peers agree; enemies have none. The Folder battle system's own formulas do not read
traits. A pack gives each trait its name and description in the text tables `trait_names` and `trait_descs`
(`localization/<language>/trait_names.yaml`: `sturdy: "Sturdy"`), which the partner menu's traits page shows. The code
is `packages/engine/ruleset/src/Traits.hpp`; the care hooks are in [the partner module](../modules/game/partner.md#traits)
and the battle ones in [the battle module](../modules/game/battle.md#traits).

### Player level perks: `tamer_perks`

The optional `tamer_perks` section (schema `ruleset_tamer_perks`, in no base ruleset) lists, by player level (1 to
10, each once), knobs that change a few systems from that level on. For each knob the value in force is the one of
the highest listed level at most the player's that sets it, so a later level replaces an earlier one (level 7's regen
12 replaces level 1's 6) and level 0 has none:

```yaml
# rules/<id>/tamer_perks.yaml
levels:
  - {level: 1, move_regen_percent_per_hour: 6}
  - {level: 2, fishing_line_bonus: 1000}
  - {level: 3, battle_bits_percent: 10}
  - {level: 4, learn_roll_bonus: 5}
  - {level: 5, birth_lifetime_hours: 12}
  - {level: 7, move_regen_percent_per_hour: 12}
```

| Knob | What it changes |
|---|---|
| `move_regen_percent_per_hour` | The partner regains that percent of its max HP and MP (at least 1) for each game hour the player walks in the field; a game minute counts when the player moved during it |
| `fishing_line_bonus` | Added to the fishing line's tension limit with either rod (the original's are 5000 and 10000) |
| `battle_bits_percent` | A signed change of the bits a won battle gives, after `battle_extras`' `won_bits` |
| `learn_roll_bonus` | Points added to the roll of learning a technique in battle, with the partner's traits' |
| `birth_lifetime_hours` | Hours of life added to each new egg when the partner is reborn |

The session reads the section with its own (`packages/session/src/SessionRules.hpp`) and applies the knobs in
`SessionPerks.hpp`: the walking regen each tick and the new egg's lifetime there, the learning roll and the bits on the
partner's fighter (`Combatant::learnRollBonus`, `wonBitsPercent`) and the line in the fishing adapter. The player page
shows a Perks tab with every level, its perks as sentences and the levels reached
([screens](../modules/apps/screens.md)). The code is `packages/engine/ruleset/src/TamerPerks.hpp`.

### Weather effects: `weather_effects`

The optional `weather_effects` section (schema `ruleset_weather_effects`, in the base ruleset) tunes what the field's
weather changes in play while the "Weather effects" option is on. Without the section, or with the option off, the
weather changes nothing. Each block is optional:

```yaml
# rules/<id>/weather_effects.yaml
battle:
  storm: {air: 20, mech: -10, fire: -20}
  heavy_snow: {ice: 20, fire: -20}
spawns:
  heavy_snow: {chance: 12, species: {ykag: 2, yuki: 2}}
mood:
  every_minutes: 120
  liked: 1
  disliked: -1
  specialties:
    fire: {likes: clear, dislikes: heavy_rain}
  species:
    otam: {likes: heavy_rain, dislikes: clear}
exposure:
  after_minutes: 180
  every_minutes: 60
  weathers:
    storm: {tiredness: 3, sickness: 2}
fishing:
  heavy_rain: 30
  storm: -40
harvest:
  scripts: [164, 207]
  items: [meat, giant_meat, sirloin]
  look_back_hours: 48
  rain: [light_rain, heavy_rain, storm]
  wet: {rainy_hours: 22, percent: 40}
  dry: {rainy_hours: 6, percent: -30}
```

| Block | What it changes |
|---|---|
| `battle` | Per weather (`clear`, `cloudy`, `light_rain`, `heavy_rain`, `light_snow`, `heavy_snow`, `fog`, `storm`, `wind`), the percent (-100 to 200) that technique damage of each specialty (base or added by `specialties`) gains or loses in field battles |
| `spawns` | Per weather, `chance` (0 to 100) and `species` (id to weight): each plain wild enemy (the randomizer section's `enemies`) may be one of those species of its own stage while the weather lasts |
| `mood` | The weather each first specialty (`specialties`) or species (`species`, which wins) likes and dislikes; outdoors, every `every_minutes` game minutes the partner's happiness moves by `liked` or `disliked` under them |
| `exposure` | After `after_minutes` game minutes in a row outdoors under listed weathers, every `every_minutes` the weather's `tiredness` and `sickness` chances in 100; indoors or under the partner's favourite weather the count starts over |
| `fishing` | Per weather, the percent (-100 to 200) the fish's bite chances gain or lose while the player fishes outdoors under it |
| `harvest` | What the farm scripts (`scripts`) give of `items`: `wet`'s `percent` more after at least its `rainy_hours` hours under `rain` weathers in the last `look_back_hours` hours on the player's map, `dry`'s `percent` less after at most its `rainy_hours`; never under 1 |

The session's `WorldWeather` reads it (`packages/session/src/WorldWeather.hpp`); the code of the section is
`packages/game/weather/src/WeatherEffects.hpp`. The whole picture is in [weather](../modules/game/weather.md#weather-effects).

### Quirks: `quirks`

The original is only the minimum reference (decision of 2026-11-28, which supersedes the 2026-10-20 one that reproduced
every quirk and bug): its bugs are fixed in code with no flag and no option, and each one is listed as «Fixed» in its
module's parity table. A `quirks:` flag is only left for an oddity that is intended design, which a ruleset may still
change. Each section groups them in its `quirks:` mapping; `true` keeps the original's behaviour. All are mandatory,
so each ruleset decides each quirk:

```yaml
# rules/original/care.yaml
quirks:
  # partner_impl.c: handleToilet: in the American version the next warning takes twice as long.
  toilet_doubles_poop_interval: true
```

The system reads them with `readQuirks(reader, node, {"toilet_doubles_poop_interval", ...})` and asks
`quirks.on("toilet_doubles_poop_interval")`. The section's schema declares them all (`required` and
`additionalProperties: false`); a section with no quirk left has no `quirks` key.

### Approved deviations

When the design lead approves that `original` departs from the original game (for example, autosave), the value
carries a comment `# Approved deviation (YYYY-MM-DD): ...` with the reason, and if it can be turned off, a flag in the
section (for example, `autosave: { on_map_change: true, ... }` in the saving section).

### Citations

Each constant of `original` carries above it the decomp file and function that it reproduces, as in
`field/rules.yaml`: `# partner_impl.c: tickHungerMechanics: ...`. Units go in the section's header comment.

### Design lead decisions (2026-10-20)

These four format rules are approved and final:

1. `extends` replaces **whole** sections and tables; there is no deep merge of values.
2. `reload()` **discards** the values tuned live: the files rule.
3. Each quirk that a section reads is **declared in every ruleset**; there are no default values. (Since 2026-11-28
   only intended-design oddities stay as quirks; the original's bugs are fixed in code.)
4. The clock speed is a **real multiplier** (`setSpeed(x)`), not a list of steps.

## Ranges and ids

A ruleset names each individual item or technique **by its id** (`item: bandage`, `evolves_to: species_b`), never by
number: the number of an entry that a mod adds is set by the engine and depends on the mounted packages.

**Ranges only cover the original game; mods use ids.** The classes that the decomp defines by number intervals (the
meals of `item_use.meals`, `never_taken`, the `discipline_checked_below` threshold) remain ranges and thresholds of
the original's numbers, with their citation, but only match entries of the original, never one that the engine
numbered. Each one also accepts ids:

```yaml
meals:
  - { from: 38, to: 70 }   # the original's numbers
  - example_mod:honey_bun  # a mod's meal, by id
refusal:
  discipline_checked_below: 38
  discipline_checked_ids: [example_mod:honey_bun]
```

Techniques follow the same rule, with optional sibling id keys next to each range or threshold:

| Section | Original's range or threshold | Ids |
|---|---|---|
| `battle.moves` | `finisher_first_index`..`finisher_last_index` | `finisher_ids` |
| `battle.moves` | `learnable_below_index` | `learnable_ids` |
| `evolution.requirements` | `mastered_moves_below` | `mastered_move_ids` |
| `evolution.moves` | `finisher_first`..`finisher_end` | `finisher_ids` |
| `evolution.moves` | `specialty_blocks` + `block_size` | `specialty_block_ids` (specialty → ids) |

This way a mod adds a finisher or a technique from a specialty block without code: it defines it in `data/moves` and
names its id in its ruleset's id key.

When loading, each number in a range must be an entry of the original and each id an entry of the composed table; if
not, the session does not start and says which rule and which number or id. `dwx validate` checks the ids with the
`entryReference` annotation of the schemas.

## How a system uses it

1. **Its section.** The system defines its struct and reads it from the section with `assets::YamlReader`, with the
   errors at the file's line and column (`reader.finish(value, section.file)`).
2. **Its check.** It provides a `SectionCheck` that reads the section and discards the result. The app gathers those of
   all the systems into `SectionChecks` and gives them to the `RulesetStore`: this way a load, a reload or a tuned
   value that the system would not accept is rejected before anyone sees it.
3. **Revision.** It keeps the `revision()` with which it read its section and reads it again when it changes.

```cpp
// packages/game/partner (example)
core::Result<CareRules> readCareRules(const ruleset::Section& section);

ruleset::SectionChecks checks{{"care", [](const ruleset::Section& s) -> core::Result<void> {
    if (auto read = readCareRules(s); !read) return std::unexpected{read.error()};
    return {};
}}};
auto store = ruleset::RulesetStore::load(vfs, "original", checks);
auto care = readCareRules(*store->current().section("care"));
auto clock = ruleset::GameClock{*ruleset::readClockRules(store->current())};
std::uint64_t seen = store->revision();
// every tick:
clock.advance(dt);
if (store->revision() != seen) { care = readCareRules(*store->current().section("care")); seen = store->revision(); }
```

### Strategies

A rule that is logic and not a number (how an evolution is chosen, how the battle AI decides) goes behind an
interface. The system declares the interface and a `StrategyRegistry`, registers `original` and the others, and the
section says which to use:

```cpp
struct EvolutionSelection { virtual ~EvolutionSelection() = default; virtual int pick(/*...*/) = 0; };
ruleset::StrategyRegistry<EvolutionSelection> selections{"evolution selection"};
selections.add("original", [] { return std::make_unique<OriginalSelection>(); });

// In the section's check: an unknown name is an error on its line.
selections.check(section, "selection");
// When reading the section:
auto selection = selections.create(section, "selection");   // evolution.yaml: `selection: original`
```

The error says the file, the line, the column and the known names:
`.../rules/original/evolution.yaml: line 3, column 12: unknown evolution selection 'newest'; known: original`.
Strategies in Lua will come with their own implementation of the registry; the manifest can already name the scripts
(`scripts:`).

### Randomness

The `original` ruleset uses the original's probabilities and distributions, but not its generator: the rolls are not
reproduced bit for bit (design lead decision, 2026-10-20). The rules roll with `ruleset::Random`, a seeded PCG32:
with the same seed, a test or a simulation plays the same on all platforms. `below(n)` gives 0 to n − 1, like the
original's `randomLimit(n)` (`math.c`), and `chance(p)` succeeds p times out of 100.

## Game clock

The `clock` section describes the original's clock (`clock.c: tickGameClock`): 20 frames per second, a minute every
20 frames, 30 days per year, the year goes back to 0 at 100, and a game starts at 8:00. `ruleset::GameClock` makes it
advance with real time:

- **Frames.** It counts in the original's frames, because the care rules go "every 200 frames": `frameOfDay()` is the
  original's `CURRENT_FRAME`.
- **Advance.** `advance(seconds)` returns how many minutes, hours, days and years it has crossed. A system that does
  something every hour repeats it `hours` times, so advancing days at once gives the same as playing them.
- **Speed.** `setSpeed(x)` is the fast-forward: 1 is the original's speed (one game minute per real second), 0 stops
  it, 60 makes one game hour per second and 3600, 60 game hours per second. The tests, the autotest, the simulations
  and the debug panel use it.
- **Pause and jumps.** `setRunning(false)` is the original's `stopGameTime`. `jumpTo(hour, minute)` is the jump when
  sleeping (`advanceToTime`): it only counts the change of day, not the skipped hours.
- **One per game.** The clock belongs to the game session (`packages/session`), which advances it only on the ticks in
  which the field runs game time (`FieldTiming::gameTimeRan`) and saves it with its fractions
  (`restore(frames, pending)`), so a loaded game continues the same as the saved one.

## Hot reload and tuning

`RulesetStore` holds the active ruleset:

- `reload()` reads it again from the packages after editing its files, and `select(id)` switches to another ruleset.
- `setValue(section, path, yaml)` changes a value (`"care"`, `"hunger.window_minutes"`, `"45"`) for the tuning panel.
  The path goes by keys separated by dots, and a number picks an element of a list.
- Each change goes through the checks again. If it fails, the previous ruleset stays active and the error says why. If
  it is accepted, the revision goes up.
- A reload discards the tuned values: the files rule.

The VFS reads the files every time, so editing a section and reloading is enough. A new file needs the packages to be
mounted again.

The debug overlay's [tuning panel](../modules/engine/debug.md#tuning-panel) uses all of this: it chooses the
ruleset, edits its values, shows what a reload would change, controls the clock and saves a section to its file.
Saving does not rewrite the document with `emitYaml`, which would lose the comments (the YAML tree does not keep
them): `saveSection` changes only the text of each value that differs from the file, on its line, so the decomp
citations and the order stay. A change of shape (a value that becomes a list, a new key) is not saved: the file is
edited.

The [simulations](../guides/simulations.md) (`dwe-sim`) load a ruleset the same as the game and accept the same
changes on the command line (`--set care.hunger.window_minutes=45`) to compare variants without touching the files.

## Validation

- **When loading** (`loadRuleset`): the manifest, that each table, section and script exists, `extends`, the `clock`
  section and the systems' checks. The errors say the file, the line and the column.
- **`dwx validate --engine --with <content>/base packages/content/packs/game`**: the manifest and each section against its
  schema, and the manifest's references (tables, sections, scripts and `extends`) with `assetReference`, so a table
  missing from the base package is a problem.
- **Disc test** (`packages/engine/ruleset`, with `DWE_CONTENT`): each `original` table is in the extracted base
  package and meets its schema.
