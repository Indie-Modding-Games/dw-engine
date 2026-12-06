# randomizer

The seeded randomizer of a new game: the run's settings and seed, the rules that say what it may change, and the
deterministic picks the systems ask it for (evolutions, starter, technique learning, field enemies, items, drops).
Read [modules/game/randomizer](https://indie-modding-games.github.io/dw-engine/modules/game/randomizer).

## Public files

- `RunSettings.hpp`: the run's settings and seed
- `Randomizer.hpp`: the rules of a ruleset and the deterministic picks
- `RandomizerMapEnemies.hpp`: the field enemies of a map, by level

## Diagram

```mermaid
graph LR
  Rules[rules/id/randomizer.yaml] --> Randomizer
  RunSettings --> Randomizer
  Randomizer --> Picks[evolutions, starter, learning, items, drops]
  Randomizer --> RandomizerMapEnemies
```

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter randomizer
packages/tooling/dev.sh test --filter randomizer       # its tests (ctest label randomizer)
packages/tooling/dev.sh test --filter ...randomizer    # and those of everything that depends on it
```
