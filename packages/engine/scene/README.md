# scene

The world's entities and their components (ECS). Depends on `core` (`systems` layer, target `dwe::scene`).
Documentation: [modules/engine/scene](https://indie-modding-games.github.io/dw-engine/modules/engine/scene).

## Public files

- `SceneComponents.hpp`: the components the game systems and the app share
- `SceneWorld.hpp`: `World`, a thin owner of the entities and their components

## Diagram

```mermaid
graph LR
  GameSystems -->|move| World
  App -->|draw| World
  World --> SceneComponents
```

## Build

```sh
packages/tooling/dev.sh build --filter scene
packages/tooling/dev.sh test --filter scene       # its tests (ctest label scene)
packages/tooling/dev.sh test --filter ...scene    # and those of everything that depends on it
```
