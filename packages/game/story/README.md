# story

The story: its state and the runtime that runs the sections of the map scripts.

## Public files

- `NpcOrders.hpp`: the orders that put the map's NPCs on the field and take them off
- `PartnerRoutines.hpp`: the scenes a script starts on the partner and the player
- `ScreenHistory.hpp`: the screen the player came from
- `ScriptMotion.hpp`: the story's moves of the characters and the camera; its orders and waits live in `src/motion`
- `SectionHost.hpp`: what the runner asks of the session to run a section
- `StoryBattle.hpp`: the story's battles and what their outcome does to the script
- `StoryDialogue.hpp`: the story's textboxes, speakers and pages; its orders and frame ticks live in `src/dialogue`
- `StoryFrameSystems.hpp`: what runs inside the story's frame besides the sections
- `StoryMedals.hpp`: the medals earned while walking the field
- `StoryNames.hpp`: the names the tools show for triggers and variables
- `StoryNewDay.hpp`: what a new day does to the story's variables
- `StoryOrders.hpp`: the orders that change only the story's state
- `StoryPorts.hpp`: what the orders read and change outside the runner
- `StoryProsperity.hpp`: the city's prosperity and the screen a finished game continues on
- `StoryRoutines.hpp`: the story's numbered routines
- `StoryRunner.hpp`: the one interpreter of the story; its section stack, waits and map script live in `src/runner`
- `StoryState.hpp`: the state of the story: triggers, variables and flags
- `StoryStateYaml.hpp`: the story state as YAML for its save section
- `StoryTask.hpp`: the waits another system ends

## Diagram

```mermaid
graph LR
  Session -->|SectionHost| StoryRunner
  StoryRunner --> StoryOrders --> StoryState
  StoryRunner --> NpcOrders
  StoryRunner --> StoryRoutines --> PartnerRoutines
  StoryRunner --> StoryBattle
  StoryRunner --> StoryDialogue
  StoryRunner --> StoryTask
  StoryFrameSystems --> ScriptMotion
  StoryOrders -->|StoryPorts| Session
  StoryStateYaml --> StoryState
```

## Package

- Folder: `packages/game/story`; CMake targets: `dwe::story` (`game` layer).
- Depends on: `assets`, `core`.
- Documentation: [modules/game/story](https://indie-modding-games.github.io/dw-engine/modules/game/story).

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter story
packages/tooling/dev.sh test --filter story       # its tests (ctest label story)
packages/tooling/dev.sh test --filter ...story    # and those of everything that depends on it
```
