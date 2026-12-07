# 0029. A sixth level, Mega, for community species only

- **Status:** Proposed
- **Date:** 2026-12-06

## Context

The original has five levels, Fresh to Ultimate, and so did the species folder format (`level` 1 to 5). Modders want
a line that goes one step further, rookie → champion → ultimate → mega. The engine already had a Mega step, an option
of the hidden content (`mega_step`), but its Megas are level 5 species with a flag, decided per ruleset, so a species
pack could not make one. Several systems keep values by level (training gains, tournament win chances, stand-in rows,
the chart's boxes), and every one of them must keep working, and keep its values for the base game.

## Decision

`level: 6` is Mega, allowed only for installed species: the species loader and the launcher accept it, and a disc
species stays at 5. A Mega is reached only through edges: an ultimate whose paths lead to a Mega checks again from the
`mega` hours of `evolution.yaml` (120) and picks like a champion; reaching it restarts the counter, gives 72 hours of
life and raises the player level, the same numbers as the Mega step, whose own section still wins when it is on. A Mega
is the last step. Wherever a table has a value per level and the original stops at 5, a Mega takes the ultimate's.
The chart puts Megas in the Mega box the Mega step already drew. The behavior is described in
[species.md](../modding/species.md#levels) and [evolution](../modules/game/evolution.md#mega-level-community-species).

## Consequences

- A species pack makes a Mega with one number and one edge; no ruleset is needed.
- The base game does not change: no base ultimate has a Mega target, so none checks again, and no table loses or
  changes a value.
- Saves only keep species ids, so no save format changes; the co-op catalog hash already covers every species file.
- The levels enums gain `Mega`, so every switch on them has to say what a Mega does.
- A Mega reuses the ultimate's values; a ruleset that wants other ones for Megas needs new keys later.

## Alternatives rejected

- **Megas as level 5 with a flag in species.yaml (as the Mega step does):** the chart, the launcher and the menus
  could not tell a Mega's level, and every rule would need the flag besides the level.
- **A ruleset per Mega:** a species would need a ruleset to be complete, and two packs could not both add one.
- **Turning the Mega step on for every ultimate:** every base ultimate would start checking at 120 hours, a change to
  the base game's outlook and timers.
