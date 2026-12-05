# game

`dwe-game`, the game: the composition root that opens the window, mounts the packages, builds the features and runs the
field, the battles and the menus frame by frame. Built as the `game` program (`apps` layer) over `dwe_game_core`; its
tests are `dwe_game_tests`. Documentation: [modules/apps/game](https://indie-modding-games.github.io/dw-engine/modules/apps/game).

## Public files

- `App.hpp`: the game's run: its core (platform, window, content, UI), the game on it, the loop and the exit code
- `Composition.hpp`: the hand-written composition root that builds every feature with its ports
- `SessionFeatures.hpp`: the features and controllers that live as long as one game, and their routes
- `SessionLifecycle.hpp`: the features' lifecycle as a session system (a new game, a loaded save)
- `StoryBirdTransport.hpp`: opens the bird transport on the story's screen, over the field's ports

## Diagram

```mermaid
graph LR
  main[main.cpp] --> App
  App --> Composition
  Composition --> Features[packages/features/*]
  Composition --> SessionFeatures
  SessionFeatures --> Session[packages/session]
  App --> Shell[platform/ PlatformShell, android]
```

Build and test only this package: `packages/tooling/dev.sh build --filter game` and
`packages/tooling/dev.sh test --filter game` (ctest label game).
