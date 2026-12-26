# curling

The stones minigame of the frozen lake as a deterministic simulation with no screen: two throwers send five stones
each down the rink at a target, past three obstacles; the stones slide, bounce and knock each other and the rings
they rest in score. The app draws what `Match` tells it. Read [modules/game/curling](https://docs.project-folder.com/modules/game/curling).

## Public files

- `Curling.hpp`: `Match`, one frame of the match at a time, and what it shows
- `CurlingAimLine.hpp`: the dotted aim line ahead of the stone in a hand
- `CurlingCast.hpp`: the throwers and the partner, where the stone in a hand rides and their facing
- `CurlingEventLog.hpp`: what a frame tells the app (sounds, prompts, camera, animations)
- `CurlingMatchParts.hpp`: the match's parts the phase steps play together
- `CurlingPromptBox.hpp`: the play / rules prompt and the hint pages
- `CurlingRink.hpp`: the ice and its stones, their physics and the rings they rest in
- `CurlingScoreTally.hpp`: the score tally after a throw
- `CurlingTurn.hpp`: the turn's registers (phase, thrower, stone, aim, power)
- `CurlingTypes.hpp`: the rules, stones, teams, phases and events

## Diagram

```mermaid
graph LR
  App -->|tick buttons| Match
  Match --> MatchParts
  MatchParts --> Rink & ScoreTally & PromptBox & AimLine & Cast & TurnState
  MatchParts -->|opponent's shot| OpponentPlanner[opponent/]
  MatchParts --> EventLog -->|events| App
```

Build and test only this package: `packages/tooling/dev.sh test --filter curling`.
