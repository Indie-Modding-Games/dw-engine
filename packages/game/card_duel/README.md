# card_duel

The card duel's rules as a deterministic simulation with no screen: the cards, decks and computer lists of the card
pack, the turn machine, the battle, evolving, points, the effect language of the support cards and the computer
duellist. The pack comes
from the player's own card-game disc; without it the duels stay locked. Read
[modules/game/card_duel](https://docs.project-folder.com/modules/game/card_duel).

## Public files

- `CardDeck.hpp`: the player's own decks (`rules/<id>/card_deck.yaml`): what a deck may hold, filling it, cards that go together
- `CardDeckShelf.hpp`: the decks a player keeps, with their names and the one in use
- `CardDuel.hpp`: the duel: start from a seed and two decks, legal moves, apply a move, replay
- `CardDuelAi.hpp`: the computer duellist: the original's decisions by each deck's styles, with a skill layer
- `CardDuelCards.hpp`: cards (creature, option, evolve), effect scripts, decks and the computer's card lists
- `CardDuelEffects.hpp`: the support cards' effect language, the cross effects and the battle
- `CardDuelEvents.hpp`: what a move made happen, for the screen to play back
- `CardDuelMatch.hpp`: a duel against the computer: the player's moves, the computer's replies, beats to play back
- `CardDuelRules.hpp`: the in-game duels' rules section (`rules/<id>/card_duel.yaml`)
- `CardDuelLoader.hpp`: reads the pack's `duel/cards.yaml`, `duel/decks.yaml`, `duel/ai.yaml` and `duel/texts.yaml`
- `CardDuelSeats.hpp`: who sits at the table (`duel/seats.yaml`): each rival's table, card back and portrait
- `CardDuelMusic.hpp`: the music of the tables (`duel/music.yaml`): each theme's track and the two endings
- `CardDuelFigures.hpp`: the two creatures that stand on a table: how they act (`duel/figure_acts.yaml`), their places,
  light and bodies (`duel/figures.yaml`)
- `DuelFigureDirector.hpp`: what each of them does as the duel goes
- `CardLesson.hpp`: the duel that teaches how to play (`rules/<id>/card_lesson.yaml`): its decks in order and its steps
- `CardSounds.hpp`: what the cards' movements sound like (`duel/sounds.yaml`)
- `CardDuelState.hpp`: the duel's state: zones, the active creatures' registers, the rules as data
- `CardEffectWords.hpp`: what a card's effect says, as phrases to write in any language

## Diagram

```mermaid
graph LR
  Pack[card pack duel/] -->|loadCardDuelData| Data[CardDuelData]
  Data --> Duel
  Owned[cards owned] --> Book[DeckRulebook]
  Data --> Book
  Book -->|a deck that can duel| Setup
  Setup[DuelSetup: seed, decks] --> Duel
  Moves[Move] -->|apply| Duel
  Duel -->|DuelEvents| Screen[duel screen]
  Duel --> State[DuelState]
  State -->|decide| Ai[DuelAi]
  Ai -->|Move| Duel
```

## Package

- Folder: `packages/game/card_duel`; CMake targets: `dwe::card_duel` (`game` layer).
- Depends on: `assets`, `core`, `ruleset`.
- Documentation: [modules/game/card_duel](https://docs.project-folder.com/modules/game/card_duel).

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter card_duel
packages/tooling/dev.sh test --filter card_duel       # its tests (ctest label card_duel)
packages/tooling/dev.sh test --filter ...card_duel    # and those of everything that depends on it
```
