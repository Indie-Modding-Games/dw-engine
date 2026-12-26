# Optional content

Everything that is not the base game can be removed (plan D11): mods, installed species, UI addons and optional
features. Removing or breaking one never stops the game, never breaks a save, and the load report says what was left
out and what the game did instead.

## References and their plan B

Content names other content by id. Each kind of reference has one written plan B
(`packages/engine/modules/src/ReferenceFallback.cpp`), and every note of the load report names it:

| Reference | When the target is missing | Kind |
|---|---|---|
| `evolution_edge` | The edge is pruned | `pruned` |
| `model` | A stand-in model draws it: its `drawn_as` form or a generic one | `fallback` |
| `map_spawn` | That spawn is skipped; noted when the map is entered (`dwx validate` lists those of a whole pack) | `pruned` |
| `chart_cell` | The cell is hidden and the chart is laid out again | `pruned` |
| `partner_species` | The partner plays as the last installed form of its line (or the new game's partner when none is) until the species is back | `fallback` |
| `ruleset_species` | The mod ruleset's row that names it is left out (in the base game's rulesets it is an error) | `pruned` |
| `species` | Only that species is turned off | `disabled` |
| `mod` | Only that mod is turned off | `disabled` |
| `ui_addon` | The default skin is used | `fallback` |
| `optional_feature` | Its null object runs and its menu is hidden | `disabled` |
| `save_data` | The save keeps it untouched and writes it back | `kept` |
| `species_sound` | The sound of the species it is `like` plays, or the generic one | `fallback` |

Two contents that declare the same reference differently are a `conflict`: the later one wins.

## The load report

`--load-report <file>` makes the game write the report there at start and again after each note, so the file always
has the last state (`modules::LoadReport`). The launcher passes `<data>/load_report.yaml` with `--species` and shows it
in the Species tab. Format 2:

```yaml
format: 2
notes:
  - reference: mod
    kind: disabled
    what: "mods/broken_mod"
    why: "ruleset original: data/items.yaml: line 3: bad indent"
    fallback: "only that mod is turned off"
essentials:
  - what: "agum"
    why: "named by rules/original/new_game.yaml"
```

## A failing mod

A mod whose manifest, dependencies or API do not fit is left out at mount. A mod that mounts but breaks the game is
found by the mount's check (`apps/game/src/core/content/ModProbe.cpp`): with each set of mods the mount tries, a new
game is started on the chosen ruleset and on every ruleset a mod adds or changes. A mod that makes that fail is left
out like one that does not mount, and only that mod: the others are tried one by one. Without mods nothing is checked.

A mod ruleset that names a community species (`author:name`) that is not installed loses only those rows
(`pruneAbsentSpecies`); a missing base species stays an error. A mod map whose NPC slot names a missing species skips
that spawn.

## A failing UI addon

A UI addon that does not load gives the default skin back at once. One that loads but whose scripts keep failing
while it runs (three failures, `UiAddonFailuresBeforeFallback`) does too, with the notice
`ui_notice.reason.failing` and a `ui_addon` note. The player's pick stays saved, so the addon is tried again on the
next start.

## Saves

A save keeps what this game cannot read, both ways:

- Sections no system registers (a mod's, a newer game's) are kept and written back unchanged.
- A partner whose species is not installed plays as a stand-in; the save keeps the species and its line.
- An egg is never saved: the egg box offers the eggs installed now, and the baby that hatched is the partner's
  species like any other. An egg whose baby is missing is left out of the box (`disabled`).
- Bag stacks whose items no pack has wait in the `items_set_aside` section, which an older game leaves untouched,
  and go back into the bag once the item is there again.

A save or section from a newer format version is refused, never half read.

## Essentials

What the base game needs is computed, not listed: every species id that the engine's own packs name under `rules/`,
`map/` and `story/` (`apps/game/src/core/content/EssentialContent.cpp`). They are written as `essentials` in the load
report; the launcher will not remove or turn off a species listed there. A base ruleset that names a missing species
is an error; in a mod it is a warning and the row is left out.

## The chaos test

`apps/game/tests/core/content/ChaosTests.cpp` removes or breaks the optional content at random (a mod with a species
and a map, a game mode mod, an installed species) over fixed seeds. Each time the game mounts, starts a new game,
loads a save made with all of it, plays a minute and saves again; at the end, with everything back, the save is whole.
It runs on stand-in content in CI (the `Chaos test` step, ctest `game.chaos`) and on the extracted disc when
`DWE_CONTENT` is set.
