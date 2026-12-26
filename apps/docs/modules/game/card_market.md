# card_market

The card shops by packs (`dwe::game::card_market`, `game` layer): what each pack holds, how it rolls, which shop sells it, what a spare copy is worth and the steps of the collection. It draws nothing and depends on `core`, `assets` and `ruleset`. The packs need the card pack ([card_duel](card_duel.md)); without it, or with the option `card_shop` off, every card shop is the original's.

## Rules

`parseCardMarketRules` reads `rules/<id>/card_market.yaml` (schema `ruleset_card_market.schema.json`). The menu's odds and the roll read the same numbers.

| Key | Meaning |
|---|---|
| `sets` | the collections: every card, by its number in the card pack, under its rarity (`c`, `r`, `s`, `ss`). A card is in one set |
| `rolls` | how a pack rolls: `slots` of plain cards with their odds, the `last` card (`s` and `ss`; the rest is an R creature), the `pity` and `shiny_one_in` |
| `packs` | a pack: its `sets`, `roll`, `price` and `box`; one with no price is only won. With `duel_wins` one comes every so many duels won at the hardest training level. `original: true` is the pack of the game's own collectible cards, with `always_new` |
| `shops` | the shops by number, their `map` and what they sell, each at its own price when it gives one |
| `shelf` | how many packs a shop has at most (`size`), all kinds together, and how many more come each day of the game (`per_day`). Without it the shops never run out |
| `spares` | the copies a deck uses (`keep`) and what each one past them gives, in bits or points |
| `exchange` | the points a chosen card costs. A set with `exchange: false` gives none |
| `history` | how many of the last packs a save remembers |
| `album` | the collection's steps: a `set`, or a `count` of different cards, and the prize |

## Opening a pack

`PackRoller::open(pack, counters, random)` gives the pack's cards in the order they come out. It uses only the generator it is given, so a save and its seed open the same cards.

- The last card is the best one: S, SS or an R creature.
- `PackCounters` is the luck of one set: packs since the last S or better, packs since the last SS, whether the next SS is the featured one. A new S comes within `s_within` packs. From pack `ss_rises_from` without an SS the chance rises by `ss_step` each pack, and pack `ss_sure_at` has it (`ssChance`).
- Half of the SS are the set's featured card. After another one, the next SS is the featured. Once it comes out, the next SS of the set is featured. Nothing depends on the date.
- `boxCard` is the shiny S a box of ten adds. Any other card is shiny one time in `shiny_one_in`; it plays the same.

`lastCardOdds` gives the last card's chances for a set's counters, and `longRunOdds` those of a pack and of all cards over many packs. With the game's numbers a pack's best card is R 67.9 %, S 26.1 % and SS 6.0 %, and an SS takes 16.6 packs on average, 25 at most for 95 % of the players and never more than 30.

## The original's pack

The original gives three cards for 500 bits, each rolled on its own, so the last cards of the 64 take about 630 packs. While the packs are sold, `always_new` of the three are repeated until they are ones the player never had (`CardCollection::drawMissingCard`), which takes about 48 packs. A card once had stays had after its last copy is sold or handed in: the save keeps it under `obtained` in its `cards` section, and a save without the key counts the cards it holds. Once every card was had it is a plain roll. With the packs off nothing changes: the same draws from the same generator state.

## The collection

`setProgress`, `rarityProgress`, `albumProgress` and `stepProgress` count different cards; shiny copies do not count apart. `prizePack` is the pack a step gives: its own, or for `another` the one of the set with the most cards missing. `spareCopies` lists the copies past `keep`.

## In the game

`session::CardMarket` holds the open shop, sells and opens packs, takes spares back and gives the steps ([session](../apps/session.md)). Routine 267 opens the shop whose number the operand variable holds, and goes on at once while no packs are sold. Story patches ask first with improvement 4 of routine 261. Routine 14, the original's card shop, opens the menu of packs instead of its buy and sell lists.

## The exchange

A shop with `exchange` has no rack: it opens on the collection's missing cards and gives the one up close for the points of the spare copies (`MarketCounter::exchange`). It is the merit exchange: its keeper asks whether the player wants merit points or duel cards (`story/patches/card_market_135.lua`). It is the only place for the cards of the set `story`, which are in no pack.

## The shelves

Each shop has a shelf of its own, `MarketShelves`: ten packs, two more each day of the game, and it starts full, so a box of ten needs a full one. An order takes its packs from the open shop's shelf; the packs won do not. The days are the calendar's (`CalendarAdapter::addNewDayListener`), so sleeping brings packs and waiting outside the game does not. In co-op every player has shelves of their own, as they have their own bits: a guest takes its cards and its shelves home ([co-op](../../architecture/multiplayer.md)).

## The menu

`CardMarketScreen` (`apps/game/src/card_market/`) shows the shop on the `card_market` document. `CardMarketMenu` holds what the player is looking at and turns buttons into orders, `CardPackOpening` runs the show of the packs and `CardSpares` the copies marked to hand in; `CardMarketSettings` publishes all of it as `card_market.*` ([UI API](../../modding/ui-api.md)).

- **Buy**: the rack, with one pack, five or a box of the chosen one, how the player's luck stands and the featured SS. A pack won is opened before one is paid for. V shows what a pack holds, and V again its odds in full, worked out from the rules with `longRunOdds`.
- **Opening**: Enter tears the pack, turns a card or goes on; holding it goes through everything, C turns all the cards and Tab skips. The light of the pack tells its best card and nothing better, and a card still face down is published without its number. The cards are the player's before the show starts, so skipping loses nothing. Once they show, Tab puts the chosen one in the deck in use; when it does not fit there, the [deck builder](card_duel.md#the-deck-builder) opens on it.
- **Sell**: the copies past the ones a deck uses, for bits or points, and the original's cards the player has twice, for bits, as the original's shop bought them.
- **Collection**: each set's page, its cards or only the ones missing, and the steps with their prizes.

The option `card_shop` (row "Card packs" of the Game tab, on by default, saved under `rules`) turns all of it off: the shops and the original's pack are then the original's, and what was earned stays in the save. The row is there only with the card game's pack. Classic Enhanced fixes it off.

A pack of content may bring its own pictures of the packs under `duel/pack/`; without them the interface draws a plain pack with the set's colour and sign.

## The medal

`game:card_collector` in `data/medals.yaml` has the award kind `duel_cards`, the different cards of the collection: bronze, silver and gold at its quarters and the medal with all of them ([collections](../../modding/collections.md)).

## Save

The section `card_market`. The copies themselves are in `card_duel`. An older save reads it as missing and starts with nothing opened. It is kept while the option is off.

| Key | Meaning |
|---|---|
| `sets` | by `set`: `since_s`, `since_ss`, `featured` (its place in the set's SS), `featured_sure`, `opened` and `last`, the best rarity of the last packs, oldest first |
| `shiny` | `[card, copies]` of the shiny ones among the copies |
| `free_packs` | `pack` and `count` of the packs won and not opened |
| `duel_packs` | `pack` and `count` of the packs already given for duels won; a save without it has had none |
| `shelves` | `[shop, packs]` left in the shops that are not full; a save without it has them all full |
| `points` | from spare copies |
| `steps` | the steps already given |
| `shiny_choices` | the rarities of the shiny cards still to choose |
| `back` | the player's own card back; empty for the pack's |
