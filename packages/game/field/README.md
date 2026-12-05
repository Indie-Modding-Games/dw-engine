# field

The field logic: the player moves around a map, collides, changes screens and talks to NPCs. CMake target `dwe::field`
(`game` layer) over `assets`, `core` and `scene`; `Field`'s tick is split by subsystem into `src/map/`, `src/motion/`
and `src/triggers/`. Documentation: [modules/game/field](https://indie-modding-games.github.io/dw-engine/modules/game/field).

## Public files

- `Field.hpp`: the field itself: the player, the partner, the map's NPCs and items, and what a tick decided
- `FieldRules.hpp`: the field's tunables and warp tables read from the game pack
- `FieldGrid.hpp`: movement, sight and path search against a map's collision grid
- `FieldScriptWarps.hpp`: the map changes the event scripts make, with their guards and the policy that decides them
- `FieldNpcSpawns.hpp`: the NPCs each map puts on it as it is entered
- `FieldNpcs.hpp`: the map's NPCs on the field, their moves, collisions and talks
- `FieldItems.hpp`: the items on the ground and the map's chests
- `FieldCollisionFixes.hpp`: fixes to cells of the original collision that trap or hide an exit
- `FieldExtraToilets.hpp`: optional extra toilet booths on any map
- `PartnerFollow.hpp`: how the partner follows the player
- `PlayerTrail.hpp`: the way back the player keeps on each map
- `TriggerBands.hpp`: what the player's cell does by its collision value
- `BossArrival.hpp`: the final boss's arrival, counted in frames of the original
- `WhiteFade.hpp`: the story's fade to white and back

## Diagram

```mermaid
graph LR
  App[apps/game field scene] --> Field
  Field --> Grid[FieldGrid]
  Field --> Npcs[FieldNpcs]
  Field --> Items[FieldItems]
  Field --> Follow[PartnerFollow]
  Field --> Trail[PlayerTrail]
  Field --> Warps[FieldScriptWarps]
  Warps --> Rules[FieldRules]
  Npcs --> Spawns[FieldNpcSpawns]
```

Build and test only this package: `packages/tooling/dev.sh build --filter field` and
`packages/tooling/dev.sh test --filter field` (ctest label field).
