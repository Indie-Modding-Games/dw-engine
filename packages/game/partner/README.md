# partner

Partner care: hunger, sleep, toilet, sickness and injuries, happiness and discipline, and its life.

## Public files

- `CareFrame.hpp`: one frame of the game clock as the care rules see it
- `CareRules.hpp`: the care section of a ruleset
- `FieldAnimation.hpp`: the animations the partner uses on the field
- `LifeRules.hpp`: the life section of a ruleset
- `NeedDeadlines.hpp`: how soon each need does lasting harm
- `NeedGauges.hpp`: how far each need has built up
- `Partner.hpp`: the partner: its state, the frame by frame care and its parts
- `PartnerActivities.hpp`: battles, training and time skips, which pass time in one go
- `PartnerAreaResponse.hpp`: how a species feels about a map
- `PartnerCore.hpp`: what the partner's parts share: rules, species, random numbers, state, events
- `PartnerDays.hpp`: the hours and days the partner lives through
- `PartnerEffects.hpp`: what items and care do to the partner
- `PartnerEvents.hpp`: what happened to the partner, for the UI and the session
- `PartnerGrowth.hpp`: what the evolution, battle and story systems write into the partner
- `PartnerHealth.hpp`: sickness, injuries, lives, lifetime and death
- `PartnerHunger.hpp`: hunger, meals and food
- `PartnerLineage.hpp`: which species the partner is: new game, load, evolution, rebirth, stand-ins
- `PartnerMessages.hpp`: the error messages of the partner module
- `PartnerMood.hpp`: happiness, discipline, tiredness, praise and scolds
- `PartnerRest.hpp`: sleep and the rest a night gives
- `PartnerRules.hpp`: everything the partner reads from a ruleset
- `PartnerSchedule.hpp`: when the partner gets sleepy and hungry next
- `PartnerSpecies.hpp`: what the partner reads of its species
- `PartnerState.hpp`: the partner's state and stats
- `PartnerStateYaml.hpp`: the partner state as YAML for its save section
- `PartnerStrategies.hpp`: the partner rules that are logic rather than numbers
- `PartnerToilet.hpp`: the toilet, the piles on the ground and the virus bar
- `PoopPiles.hpp`: the piles the partner leaves on the maps
- `TrainingRules.hpp`: the training section of a ruleset

## Diagram

```mermaid
graph LR
  Session -->|tick, feed, train| Partner
  Partner -->|hunger, toilet, rest, mood, health, activities, growth, lineage| PartnerCore
  PartnerCore --> PartnerState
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
