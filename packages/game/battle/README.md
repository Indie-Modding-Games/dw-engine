# battle

The rules of combat as a deterministic simulation with no screen, at the original's 20 frames a second: the fighters,
their moves, statuses and decisions, the classic and the Folder battle systems, the effect scripts and what the
battle shows over the fighters. The session starts a `Battle`, feeds it commands and reads its events and result.
Read [modules/game/battle](https://docs.project-folder.com/modules/game/battle).

## Public files

- `Battle.hpp`: `Battle`, the facade the session drives, its setup and its result
- `BattleAftermathRules.hpp`: the ruleset's endings, care consequences and rewards
- `BattleBoostedMoves.hpp`: the optional `boosted_moves` section, each species' better technique
- `BattleCombatant.hpp`: a fighter's equipped moves, type, pace and place on the ground
- `BattleControls.hpp`: the facade's grouped controls (commands, bag, interventions, surroundings)
- `BattleEvents.hpp`: what happened in a frame, for the UI's animations, numbers and sounds
- `BattleExtraRules.hpp`: the optional battle_extras section: rules the original does not have, each one off unless turned on
- `BattleFighter.hpp`: `Fighter` and its parts (body, motion, plan, clash, gauges)
- `BattleFlights.hpp`: when and where a move's effect touches a fighter
- `BattleFolderState.hpp`: the Folder battle's orders, stances and defense bars
- `BattleGround.hpp`: the battle's ground and the screen points over it
- `BattleItems.hpp`: what an item thrown at the partner does when it lands
- `BattleJoining.hpp`: whether the other enemies on screen join a battle
- `BattleMessages.hpp`: the module's error messages
- `BattleModeRules.hpp`: the joining, versus and co-op scaling rules
- `BattleMotion.hpp`: every clip of a fighter's model by the original's animation id
- `BattleMoves.hpp`: a move as the battle uses it, its reach, status and flags
- `BattleRules.hpp`: the `battle` section of a ruleset, grouped by concern
- `BattleSimulation.hpp`: batches of battles and their win rates
- `BattleState.hpp`: the commands and `BattleState` by concern (roster, shots, clocks, scene)
- `BattleStrategies.hpp`: what a strategy may look at and the strategy registries
- `BattleSystemId.hpp`: the classic or the Folder battle system
- `BattleTextKeys.hpp`: the localisation keys of what the battle shows
- `BattleWeather.hpp`: the field's weather in a battle: its name for the HUD and its change to each specialty's damage
- `BattleWildEvolution.hpp`: what a wild enemy turns into: the target species, its stats and moves
- `CoopScaling.hpp`: the co-op difficulty and its scaling factors
- `EffectBodies.hpp`: what an effect knows of a fighter
- `EffectGeometry.hpp`: the effect scripts' vectors and colours
- `EffectRunner.hpp`: the battle's effect scripts, run once per battle frame
- `EffectShapes.hpp`: the shapes the effects draw and how they mix
- `EffectSounds.hpp`: where the effect scripts' sounds go
- `EffectView.hpp`: what the battle's camera shows, for the effects
- `FighterParticles.hpp`: the particles a hit's spark leaves on a fighter
- `HitParticles.hpp`: the flashes and clouds of a hit
- `PlayerRetreat.hpp`: the player's run back as a battle opens
- `StatusAuras.hpp`: the finisher's aura and the item bursts
- `StatusBuffs.hpp`: the stat disk and the cure's rings
- `StatusMarks.hpp`: the poison, confusion and stun marks over the fighters
- `StatusVisuals.hpp`: what the original shows over the fighters, the three above together

## Diagram

```mermaid
graph LR
  Session -->|start, command, step| Battle
  Battle --> BattleCore[core/]
  BattleCore --> Classic[classic/] & Folder[folder/]
  BattleCore --> Mechanics[mechanics/: actions, attacks, decisions, movement, status, effects]
  Rules[rules/ readers] --> BattleRules --> BattleCore
  BattleStrategies --> Mechanics
  BattleCore -->|BattleEvents, BattleResult| Session
  EffectRunner & StatusVisuals & HitParticles -->|drawn by| App
```

Build and test only this package: `packages/tooling/dev.sh test --filter battle`.
