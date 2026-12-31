# game

`dwe-game`, the game: the composition root that opens the window, mounts the packages, builds the features and runs the
field, the battles and the menus frame by frame. Built as the `game` program (`apps` layer) over `dwe_game_core`; its
tests are `dwe_game_tests`. Documentation: [modules/apps/game](https://docs.project-folder.com/modules/apps/game).

## Public files

- `App.hpp`: the game's run: its core (platform, window, content, UI), the game on it, the loop and the exit code
- `Composition.hpp`: the hand-written composition root that builds every feature with its ports
- `FieldClaims.hpp`: what has the field on this frame
- `GameSpeed.hpp`: game speed: one, two or four logic ticks for each of the clock's
- `MinimapMarks.hpp`: what the minimap marks: doors, people and the way out beside the player
- `MinimapPicture.hpp`: a map's small picture as the minimap lays it under its grid
- `OwnOptions.hpp`: the options a playthrough keeps for itself, over the player's own settings
- `ScreenshotTaker.hpp`: the player's screenshot: F8 or Print Screen saves the next frame as a PNG
- `SessionFeatures.hpp`: the features and controllers that live as long as one game, and their routes
- `SessionLifecycle.hpp`: the features' lifecycle as a session system (a new game, a loaded save)
- `StoryBirdTransport.hpp`: opens the bird transport on the story's screen, over the field's ports
- `WalkAsRookie.hpp`: walk as Rookie: a partner past Rookie walks the field as the Rookie it was in this life

## Diagram

```mermaid
graph LR
  main[main.cpp] --> App
  App --> Composition
  Composition --> Features[packages/features/*]
  Composition --> SessionFeatures
  SessionFeatures --> Session[packages/session]
  App --> Shell[platform/ PlatformShell, android]
  Shell -->|first start| Clips[drawn_clips/ DrawnClipsStart]
  Clips --> Polish[dw-extractor: polish]
```

Build and test only this package: `packages/tooling/dev.sh build --filter game` and
`packages/tooling/dev.sh test --filter game` (ctest label game).
