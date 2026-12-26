# tournament

The arena's tournaments: the rivals a cup draws, the bracket of eight with the matches the player does not play
rolled by level, the rivals' stats and moves, the prizes, and what a cup shows around its fights (the bracket, the
match intro and cameras, the champion's podium). Read [modules/game/tournament](https://docs.project-folder.com/modules/game/tournament).

## Public files

- `BracketAnimation.hpp`: the bracket shown before each of the partner's matches
- `BracketLayout.hpp`: the bracket's rows, paths and sprites
- `ChampionShow.hpp`: the cup won, the fade and the podium
- `TournamentCupExtras.hpp`: the bracket's look, a cup's extra prizes and the tournaments' medal
- `Tournament.hpp`: the cups, their rivals, the bracket and the rules
- `TournamentMatchShow.hpp`: what a match shows around the fight (intro, cameras, score)
- `TournamentYaml.hpp`: the YAML readers the tournament rules share

## Diagram

```mermaid
graph LR
  Ruleset[tournament.yaml] --> TournamentRules --> Cup[Tournament]
  TournamentCupExtras --> Cup
  Cup --> BracketAnimation --> BracketLayout
  Cup --> MatchShow[TournamentMatchShow: show/]
  Cup --> ChampionShow
```

Build and test only this package: `packages/tooling/dev.sh test --filter tournament`.
