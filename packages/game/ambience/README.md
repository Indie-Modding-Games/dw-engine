# ambience

The nature sound of the field's maps: birds, water and wind, by the hour, the weather and where the player is.

## Public files

- `AmbienceTypes.hpp`: the packs' data (`AssetsAmbience.hpp`), by this package's names
- `MapAmbience.hpp`: what one map sounds like: its own file over its region's defaults
- `AmbienceDirector.hpp`: what sounds at each frame, without playing it
- `AmbienceMoment.hpp`: what the director hears of the game, and the loops and calls it gives
- `AmbienceSpace.hpp`: the volume and the side of a place by where the player stands
- `BedMix.hpp`: the bed's loops, crossed by the hour, the rain and the map
- `SourceMix.hpp`: the loops of the nearest places
- `AnimalCalls.hpp`: the animals' calls
- `ShoreWaves.hpp`: the sound of each wave a map draws

## Diagram

```mermaid
graph LR
  Packs -->|field/ambience| AmbienceCatalog
  Packs -->|map/id/ambience| MapAmbience
  AmbienceCatalog --> AmbienceDirector
  MapAmbience --> AmbienceDirector
  Game -->|hour, weather, scene, player, waves| AmbienceDirector
  AmbienceDirector -->|loops, calls| Audio
```

## Package

- Folder: `packages/game/ambience`; CMake targets: `dwe::ambience` (`game` layer).
- Depends on: `assets`, `core`.
- Documentation: [modules/game/ambience](https://indie-modding-games.github.io/dw-engine/modules/game/ambience).

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter ambience
packages/tooling/dev.sh test --filter ambience       # its tests (ctest label ambience)
packages/tooling/dev.sh test --filter ...ambience    # and those of everything that depends on it
```
