# ruleset

The ruleset format: it loads the packs' `rules/<id>/`, follows `extends` and validates the rule tables that the game's
systems read, and keeps the active ruleset of a running game. Target `dwe::ruleset` (`services` layer); depends on
`assets`, `core` and `species`. Read [modules/engine/ruleset](https://docs.project-folder.com/modules/engine/ruleset).

## Public files

- `GameCalendar.hpp`: the game's hours, days and years counted in frames
- `GameClock.hpp`: the running game clock, its pace and its pause
- `InstalledEdges.hpp`: the installed species' evolution edges over a patched evolution table
- `Ruleset.hpp`: a loaded ruleset, its sections and its values by path
- `RulesetMessages.hpp`: the module's error messages, as format templates
- `RulesetPatches.hpp`: a ruleset's patches: a section changed key by key and a table's entries changed field by field
- `RulesetRandom.hpp`: the seeded random numbers rules draw from
- `RulesetSectionFile.hpp`: writes tuned values back into a section's file, keeping its comments
- `RulesetStore.hpp`: the active ruleset, reloaded, switched or tuned while the game runs
- `RulesetStrategy.hpp`: rules that are logic, picked by name from a registry
- `RulesetValues.hpp`: value paths, one-line YAML values and value differences
- `Specialties.hpp`: the technique specialties a ruleset adds after the base game's seven
- `SpeciesExtra.hpp`: species added or patched by packs, and the tables patched with them
- `TamerPerks.hpp`: the player level perks: per level, the knobs that change a few systems
- `Traits.hpp`: the species traits a ruleset defines and gives to species, which only the partner has

## Diagram

```mermaid
graph LR
  Packs[packs: rules/id/] --> Manifest[RulesetManifest] --> Ruleset
  Ruleset --> RulesetStore -->|revision| Systems[game systems]
  SpeciesExtra -->|patched tables| Ruleset
  GameCalendar --> GameClock
  Tuning[tuning panel] -->|setValue| RulesetStore --> RulesetSectionFile
```

Build and test only this package: `packages/tooling/dev.sh test --filter ruleset`.
