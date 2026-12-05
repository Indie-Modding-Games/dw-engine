# partner

Partner care: hunger, sleep, toilet, sickness and injuries, happiness and discipline, and its life.

## Public files

- `CareRules.hpp`: the care section of a ruleset
- `FieldAnimation.hpp`: the animations the partner uses on the field
- `LifeRules.hpp`: the life section of a ruleset
- `NeedDeadlines.hpp`: how soon each need does lasting harm
- `NeedGauges.hpp`: how far each need has built up
- `Partner.hpp`: the partner: its needs, stats, care and life
- `PartnerAreaResponse.hpp`: how a species feels about a map
- `PartnerEffects.hpp`: what items and care do to the partner
- `PartnerEvents.hpp`: what happened to the partner, for the UI and the session
- `PartnerMessages.hpp`: the error messages of the partner module
- `PartnerRules.hpp`: everything the partner reads from a ruleset
- `PartnerSpecies.hpp`: what the partner reads of its species
- `PartnerState.hpp`: the partner's state and stats
- `PartnerStateYaml.hpp`: the partner state as YAML for its save section
- `PartnerStrategies.hpp`: the partner rules that are logic rather than numbers
- `PoopPiles.hpp`: the piles the partner leaves on the maps
- `TrainingRules.hpp`: the training section of a ruleset

## Diagram

```mermaid
graph LR
  Session -->|tick, feed, train| Partner
  Partner --> PartnerState
  Partner --> NeedGauges --> NeedDeadlines
  Partner -->|PartnerRules| CareRules & LifeRules & TrainingRules
  Partner --> PartnerStrategies
  Partner --> PartnerEvents
  Partner --> PoopPiles
  PartnerStateYaml -->|save section| PartnerState
```

## Package

- Folder: `packages/game/partner`; CMake targets: `dwe::partner` (`game` layer).
- Depends on: `assets`, `core`, `ruleset`.
- Documentation: [modules/game/partner](https://indie-modding-games.github.io/dw-engine/modules/game/partner).

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter partner
packages/tooling/dev.sh test --filter partner       # its tests (ctest label partner)
packages/tooling/dev.sh test --filter ...partner    # and those of everything that depends on it
```
