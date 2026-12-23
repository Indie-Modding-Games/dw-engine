# card_market

The shops that sell duel cards by packs, as rules with no screen: the packs and what they hold, how they roll and their
luck, which shop sells what, what a spare copy is worth and the collection's steps. The cards are those of the card
pack (`card_duel`); without it the shops stay the original's. Read
[modules/game/card_market](../../../apps/docs/modules/game/card_market.md).

## Public files

- `CardMarketRules.hpp`: the rules section (`rules/<id>/card_market.yaml`): sets, rolls, packs, shops, spares and steps
- `CardMarketPacks.hpp`: opening packs from the session's generator, the luck counters and the odds the menu shows
- `CardMarketAlbum.hpp`: the collection: progress by set, by rarity and by step, prizes and spare copies

## Diagram

```mermaid
graph LR
  Yaml[card_market.yaml] -->|parseCardMarketRules| Rules[CardMarketRules]
  Rules --> Roller[PackRoller]
  Counters[PackCounters] --> Roller
  Random[session random] --> Roller
  Roller --> Cards[PackedCard]
  Rules --> Odds[lastCardOdds, longRunOdds]
  Odds --> Menu[shop menu]
  Cards --> Menu
  Owned[OwnedCards] --> Album[progress, steps, spares]
  Album --> Menu
```

## Package

- Folder: `packages/game/card_market`; CMake targets: `dwe::card_market` (`game` layer).
- Depends on: `assets`, `core`, `ruleset`.
- Documentation: [modules/game/card_market](https://indie-modding-games.github.io/dw-engine/modules/game/card_market).

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter card_market
packages/tooling/dev.sh test --filter card_market       # its tests (ctest label card_market)
packages/tooling/dev.sh test --filter ...card_market    # and those of everything that depends on it
```
