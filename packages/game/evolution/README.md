# evolution

The partner's evolution: when it changes form, into which, and what it takes along to the new one.

## Public files

- `Evolution.hpp`: when and into what the partner evolves
- `EvolutionRoutes.hpp`: what evolves into what: requirements, paths and evolution items
- `EvolutionExtra.hpp`: the gates, fallback targets and Mega step of a ruleset's species patches
- `EvolutionInputs.hpp`: what the evolution check reads of the partner
- `EvolutionMessages.hpp`: the error messages of the evolution module
- `EvolutionMega.hpp`: the Mega level and the Mega step: who is a Mega and which Ultimates check for one
- `EvolutionNaturalTargets.hpp`: the natural evolution's choice of target and the run's natural map
- `EvolutionReferences.hpp`: the reference stats of the targets and of the developer's evolve
- `EvolutionReport.hpp`: how each candidate's requirements compare
- `EvolutionResult.hpp`: why and into what the partner evolved
- `EvolutionRules.hpp`: the evolution section of a ruleset
- `EvolutionSimulation.hpp`: the inputs of one raising at its evolution check
- `EvolutionSpecies.hpp`: the species catalogue: ids, levels, moves and models
- `EvolutionState.hpp`: the evolution state and its save section
- `EvolutionStrategies.hpp`: the strategies the rules pick by name
- `EvolutionTables.hpp`: the tables of the ruleset manifest that evolution reads

## Diagram

```mermaid
graph LR
  Session -->|EvolutionInputs| Evolution
  Evolution --> EvolutionRules -->|evolution.yaml| Ruleset
  Evolution --> EvolutionTables
  EvolutionTables --> EvolutionSpecies
  EvolutionTables --> EvolutionRoutes
  EvolutionTables --> EvolutionReferences
  EvolutionTables --> EvolutionExtra
  Evolution --> EvolutionStrategies
  Evolution --> EvolutionResult
  Evolution --> EvolutionReport
  EvolutionSimulation --> Evolution
  EvolutionState -->|save section| Evolution
```

## Package

- Folder: `packages/game/evolution`; CMake targets: `dwe::evolution` (`game` layer).
- Depends on: `assets`, `core`, `ruleset`.
- Documentation: [modules/game/evolution](https://indie-modding-games.github.io/dw-engine/modules/game/evolution).

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter evolution
packages/tooling/dev.sh test --filter evolution       # its tests (ctest label evolution)
packages/tooling/dev.sh test --filter ...evolution    # and those of everything that depends on it
```
