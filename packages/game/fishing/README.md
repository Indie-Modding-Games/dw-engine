# fishing

Fishing: the rod, the float, the line and the fish in a map's water.

## Public files

- `Fishing.hpp`: the fishing of a map: the fish, the rod, the bobber and the catch
- `FishingEffects.hpp`: the marks and ripples over the water
- `FishingLook.hpp`: how the rod, the line and the fish are drawn
- `FishingRules.hpp`: the numbers of the fishing
- `FishingView.hpp`: the fishing's camera and screen work

## Diagram

```mermaid
graph LR
  Session -->|input, tick| Fishing
  Fishing --> Rod[rod.cpp]
  Fishing --> Pond[pond.cpp]
  Fishing -->|fishing rules| FishingRules
  Fishing --> FishingEffects
  FishingLook --> Fishing
  FishingView --> Fishing
```

## Package

- Folder: `packages/game/fishing`; CMake targets: `dwe::fishing` (`game` layer).
- Depends on: `assets`, `core`, `ruleset`.
- Documentation: [modules/game/fishing](https://indie-modding-games.github.io/dw-engine/modules/game/fishing).

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter fishing
packages/tooling/dev.sh test --filter fishing       # its tests (ctest label fishing)
packages/tooling/dev.sh test --filter ...fishing    # and those of everything that depends on it
```
