# collections

What a pack adds to the player's collections: when a medal of the medal table is given, the cups'
entry rules, days and curling matches, and the arena's cup list.

## Public files

- `CollectionsMedalAward.hpp`: a medal's award conditions, read from data and checked against the game
- `CollectionsCup.hpp`: the cups of data/tournaments with a pack's fields, and who may enter
- `CollectionsCupList.hpp`: the cup list's rows (won, today, tomorrow, admitted) and its filters
- `CollectionsCupEntry.hpp`: whether the arena counter takes the partner into a pack's cup today
- `CollectionsCurlingCup.hpp`: a curling cup's run of one-against-one matches and its table
- `CollectionsMessages.hpp`: the error messages of the award lists and the cups

## Diagram

```mermaid
graph LR
  MedalTable[data/medals] -->|award| CollectionsMedalAward
  Session[MedalsAdapter] -->|facts| CollectionsMedalAward
  Tournaments[data/tournaments] --> CollectionsCup
  CollectionsCup --> CollectionsCupList
  CollectionsCupList -->|rows| CupListScreen[cup_list screen]
```

## Package

- Folder: `packages/game/collections`; CMake targets: `dwe::collections` (`game` layer).
- Depends on: `assets`, `core`.
- Documentation: [modding/collections](https://indie-modding-games.github.io/dw-engine/modding/collections).

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter collections
packages/tooling/dev.sh test --filter collections       # its tests (ctest label collections)
packages/tooling/dev.sh test --filter ...collections    # and those of everything that depends on it
```
