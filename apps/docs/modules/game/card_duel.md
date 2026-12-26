# card_duel

The card duel's rules (`dwe::game::card_duel`, `game` layer): the cards, decks and computer lists of the card pack, the turn machine, the battle, evolving, points and the support cards' effect language. It draws nothing and depends on `core`, `assets` and `ruleset`. The data comes from the player's own card-game disc, which dwx extracts into a base pack; with no such pack every duel stays locked and the engine ships no card data.

## Pack data

`loadCardDuelData(vfs)` reads three documents of the card pack and returns nothing when the pack has no `duel/cards`. Names, attack names and card texts live in the pack's `text/<language>/duel_cards` (keys `card_name.NNNN`, `card_attack_0.NNNN` to `card_attack_2.NNNN`, `card_text.NNNN`), like every base pack's text, and are never read by the rules. A condition's `compare` byte reads whole.

### `duel/cards.yaml`

`cards:` is a list. Every card has `id` (its number on the disc, 0 up), `kind` (`creature`, `option` or `evolve`) and `reward_rank` (0: never a prize).

| Field | Kinds | Meaning | Disc field |
|---|---|---|---|
| `specialty` | creature | 0 to 4 | high nibble of `attr` (+0x1A) |
| `level` | creature | 0 first, 1 armor, 2 second, 3 third | low nibble of `attr` |
| `evolve_cost` | creature | points needed to evolve into it | `dpCost` (+0x1B) |
| `point_value` | creature | points it gives in a point slot | `dpBonus` (+0x1C) |
| `hp` | creature | | `hp` (+0x1E) |
| `attacks` | creature | the three attack powers (circle, triangle, cross) | `attack[3].power` (+0x20) |
| `cross_effect` | creature | 0 to 15, what the cross attack adds | `crossEffect` (+0xE4) |
| `support` | creature, option | the support effect | see below |
| `evolve_effect` | evolve | 0 to 7, the evolve effect | `effect` (+0x1A) |

`support` has `priority` (0: never runs; 1 to 3: the order it runs in, 3 first; creature +0xE6, option +0x8C), `conditions` (up to 2) and `actions` (up to 3). Only the active entries of the disc are listed (their first byte is not 0).

- A condition: `operands` (6 pairs `[source, value]`), `ops` (4 numbers) and `compare`. Disc: `SupportCondition`, 0x20 bytes at +0x74 (creature) or +0x1C (option): `active, lhs[6], rhs[6], cmp, ops[4]`; `lhs` is the source and `rhs` the value.
- An action: `kind`, `operands` (3 pairs) and `ops` (2 numbers). Disc: `SupportAction`, 0x10 bytes at +0xB4 (creature) or +0x5C (option): `active, kind, lhs[3], rhs[3], ops[2]`.

### `duel/decks.yaml`

`decks:` is a list of the disc's preset decks: `id` (its index), `cards` (30 card ids), `cpu_style` (`place`, `attack`, `redraw`, `support`, 0 to 3 each: `cpuStyle[4]` at +0x64), `stage` (+0x6A), `stage_arg` (+0x69), `prize_pack` (+0x6B) and `partner_armor` (+0x6D).

### `duel/ai.yaml`

The card ids the computer looks for, as the executable lists them (`kaw_card_queries.c`): `voiding_cards` (`KAW_VOIDING_CARDS`), `pile_effect_cards` (`KAW_PILE_EFFECT_CARDS`), `revive_cards` (`KAW_REVIVE_CARDS`) and `recovery_cards` (`KAW_RECOVERY_CARDS`), each only up to the count the code checks. `pile_effect_min_discard` (optional) is a list of `[card, count]`: the computer plays that pile-effect card only with at least `count` cards in its discard pile (`KAW_isPileEffectCard`).

`makeCardDuelData` checks that every deck and list names a known card.

## The duel

`Duel::start(data, setup)` sets up both players from `DuelSetup` (seed, `DuelRules`, each side's 30 card ids, computer style and partner cards, and an optional first player), shuffles both decks and plays up to the first decision. `apply(move)` takes one legal move (`legalMoves()`), plays on to the next decision and returns the events for the screen to play back; a move that is not legal is refused and changes nothing. `pending()` says whose decision it is and of what kind. The engine commits every move: confirmations and undo belong to the screen.

The duel's random numbers come only from the seed (`ruleset::Random`), so the seed, the decks and the list of moves (`moves()`) replay the same duel (`Duel::replay`). A computer player rolls its choices from a stream of its own, so the replay needs only the moves.

`DuelRules` holds the numbers the disc fixes: 8 point slots, 3 wins, a point total capped at 90, stats capped at 9990, and 600 and 300 shuffle passes (opening and effects).

| Rule | Source |
|---|---|
| First player: rolled (or given by the setup); then each deck is shuffled with 600 passes, player 0 first | `initDuelState`, `KAW_runVersusIntro` |
| Shuffle: `passes` rounds over the filled slots at the end of the deck, each swapped with a random one of them | `shuffleOnlineDeck` |

## Zones

A player's cards are its deck positions 0 to 29 (the disc counted 0 to 59 and took them `% 30`).

| Zone | Rule | Source |
|---|---|---|
| Deck and discard pile | the top is the first filled slot; a card put on top fills the last empty slot, and a card already there is refused | `drawOnlineDeckCard`, `returnCardToOnlineDeck`, `discardCardToOfflineDeck` |
| Hand (4) | a drawn card fills the first free slot; a redraw discards the hand from the lowest slot and draws to 4 | `KAW_drawCardToHand`, `KAW_redrawHand` |
| Point slots (8) | a charged card goes on top; the total of the cards' point values, capped at 90 | `KAW_chargeDpCard`, the point sum of `card_zones.c` |
| Creature stack (3) | filled from the bottom; the active creature is the top one | the active-creature placing of `card_zones.c` |
| Played card | one per player; it remembers its hand slot so a cancel gives it back there | `KAW_playCardFromHand`, `KAW_playOnlineDeckTop`, `KAW_returnPlayedCard` |

Placing a creature sets its HP and attacks to `(value >> shift) / 10 * 10`, where `shift` is the stat penalty minus 1 (at least 0). Placing from the hand sets the penalty to the card's level (`KAW_setStatPenalty`), so a third-level card placed directly is at a quarter; a plain evolve keeps the penalty and an evolve card resets it to 0.

## Turn steps

The turn of the duel loop (`duel.c`), decision by decision:

| Step | Rule |
|---|---|
| Start (1, 2) | both attack choices reset; the turn player draws to 4 |
| Hand check (3) | with no active creature and no creature card in hand, the player redraws; with an empty deck the player loses (`NoCreatures`) |
| Redraw (4 to 6) | while the deck has cards: `Redraw` (then the hand check again) or `KeepHand` |
| Place (8, 9) | with no active creature: `Place` a creature card from the hand |
| Points (11 to 13) | with a creature card in hand and a free point slot: `ChargePoints` or `Skip` |
| Evolve card (14 to 18) | with an evolve card in hand: `PlayEvolveCard` or `Skip`; see Evolving |
| Evolve (19 to 21) | while a hand card is a valid target: `Evolve` (spends the points, and the step is offered again) or `Skip` |
| Battle start (23) | the turn player's creature has battled; with no foe creature the turn ends |
| Attacks (24, 25) | both players choose (`Attack` 0 circle, 1 triangle, 2 cross), in any order |
| Supports (26 to 31) | the defender, then the attacker: `Support` with a hand card that is not an evolve card, `SupportFromDeck` (the deck's top, whatever it is) or `Skip`; skipped when the hand and the deck are empty |
| Battle (32 to 35) | `KAW_resolveBattle`, then both HP become the battle's result and the knockouts are checked |
| Duel over (36) | the winner has the wins needed, or the loser has no creature on the field, in hand or in the deck |
| End (37) | the shown attacks go back to the base ones, both played cards go to the discard piles and the other player's turn starts |

## Evolving

The evolve-target check of `kaw_battle_sim.c`: the target is a creature card in hand and there is an active creature. With no evolve card in play: the active is not armor level, the target has the same specialty and the next level (a first-level active counts as level 1, so the next is the second level) and the points cover its cost. With an evolve card:

| Effect | Target | Then (`duel.c` step 18) |
|---|---|---|
| 0 plus points | not from armor; the next level; points + 20 cover the cost; any specialty | placed on top, points spent |
| 1 skip level | from the first level; same specialty; third level; points cover the cost | placed on top, points spent |
| 2 free | not from armor; no stat penalty; same specialty; the next level | placed on top, points kept |
| 3 same level | the same level; points cover the cost; any specialty | replaces the active, points spent |
| 4 devolve | not armor and a creature below | no target: the active goes, the one below comes back unweakened with double HP; battle next (step 16) |
| 5 always | any creature card | the whole stack goes, placed, points kept |
| 6 armor up | from armor; second level or higher; same specialty; points cover the cost | replaces the active, points spent |
| 7 armor down | from armor | no target; battle next (step 16) |

Every evolve card resets the stat penalty. An evolve card none of whose rules can work is discarded and the plain evolve step comes next (the any-evolve check of `kaw_battle_sim.c`). At the target the player can `Evolve`, `Skip` (the card is discarded and the battle starts, as the computer does) or `CancelEvolveCard` (the card goes back to its hand slot).

## Effect language

A support effect (`KAW_runSupportEffect`) runs its actions only when every condition holds: `(v0 op0 v1 op1 v2) compare (v3 op2 v4 op3 v5)`. An action's value is `(v2 op1 v1) op0 v0`. Operations (`KAW_calcSupportValue`): `+` and `*` cap at 9990, `-` floors at 0, `/` gives 0 when either side is 0, else the quotient rounded down to tens and at least 10. Compares (`KAW_compareSupportValues`): `<`, `<=`, `>`, `>=`, `!=`, `==`.

One card's compare byte was left unset (255), and in the original its condition never holds, so the card does nothing although its text says what it is for. Here 255 is read as `==` (`EffectCompare::Unset`) and the card works. Any other byte past the six never holds.

Operand sources (`KAW_getSupportOperand`), own is the card's player: 0 constant, 1/2 specialty, 3/4 HP before the battle, 5 to 10 circle, triangle and cross damage, 11/12 each attack (for the attack-each actions), 13/14 level, 15/16 evolve depth (1 with three creatures, 0 with two whose bottom is not first level, else -1), 17/18 the attack used, 19 the foe's support kind (0 creature, 1 option, -1 none), 20 whether the card's player defends, 21/22 hand count, 23/24 point cards, 25 own discard pile empty, 26 the register, 27/28 deck count.

Actions (`KAW_applySupportAction`); odd kinds up to 37, 43 and 50 target the foe:

| Kinds | Action |
|---|---|
| 0, 1 | set the specialty (value mod 5) |
| 2, 3 | set the HP |
| 4 to 9 | set the circle, triangle or cross damage |
| 10, 11 | set every attack, each with its own value worked out first |
| 16, 17 | force the attack used |
| 25 | set the register |
| 26, 27 | discard random hand cards |
| 28, 29 | discard the hand's support cards |
| 30, 31 | return random hand cards to the deck |
| 32, 33 | move deck cards to the discard pile |
| 34, 35 | move discard cards back to the deck |
| 36, 37 | discard point cards |
| 42, 43 | shuffle the deck (300 passes) |
| 44, 45 | void the foe's creature support, or every support |
| 46 | draw the first partner card from the deck |
| 47 | shift the foe's attack to the next one |
| 48 | revive with the value as HP |
| 49, 50 | draw cards |
| 51, 52, 53 | eat-up, counter, first attack |

The computer's look-ahead runs the battle quietly: the register actions and flags apply, the card actions do not.

### What a card says

The pack only has the card texts in the original's language. In the others the game writes the effect of a card itself, from its rules: `sayEffect` (`CardEffectWords.hpp`) turns the script into phrases, each a key of `localization/<language>/card_effect` with its numbers, colours, attacks and levels, and `cardEffectTexts` in the app puts them together as `duel_cards.card_text.<card>`, the key the screens already read. A text the pack does have wins, except the English of the cards in `duel/texts.yaml`.

`duel/texts.yaml`, in the game's own pack, lists in `own_english` the cards whose English text on the disc says something else than their effect does, or leaves out a condition, a limit or an amount. The effect script is the same as the disc's, byte by byte, so the text is what is wrong. Conditions that only ask for the cards an action takes do not count. Those are written by the game in English too. A pack over it can bring its own list.

- A phrase says a whole action, so each language orders its words its own way. What both players get, and the sums that take several actions (swapping HP, a multiplier per discarded card), have a phrase of their own. So do the cards the rival discards and the player draws, to say who draws.
- A condition goes in front. One that only asks for the cards an action takes is not said: when the action takes the player's own cards it is the price of the effect and goes in front instead. One on the rival's cards is said when the effect does more than take them, since without them none of it happens.
- An evolve card has one phrase, by its rule. The one of armor down says what it does today: the card goes and the battle starts, with the same creature (see Not yet).
- When a card has a phrase the language does not, or a shape no phrase covers, the card has no text in that language and shows whole in English: never two languages in one text.

## Battle

`KAW_resolveBattle`: each creature's HP, damage and flags reset. The effects run by priority, 3 then 2 then 1; within a priority in slot order: the option cards (turn player first), the creature cards played as support, then the cross effects. A voided support does not run; an evolve card played as support does nothing; a cross effect works only with the cross attack. Then:

1. First attack: the defender strikes first when only it has first attack; when both have it, neither does.
2. Counter: when only the attacker counters, the order turns round; when both do, every attack is 0. The countering creature (now second) takes over the foe's damage and the foe deals 0.
3. Crash: the striker's damage becomes its HP and its HP becomes 10 (with a counter the countering foe's damage becomes that HP instead).
4. Eat-up heals the striker by the damage, at most the foe's HP, capped at 9990.
5. A defender at 0 or less does not strike back; otherwise it strikes back with the same rules, and the attacker floors at 0.

Cross effects (`KAW_applyCrossEffect`, priorities `CROSS_EFFECT_ICONS`): 1 first attack, 2 to 4 zero the foe's circle, triangle or cross, 5 to 7 counter if the foe used circle, triangle or cross, 8 crash, 9 eat-up, 10 void the foe's creature support, 11 to 15 triple the cross damage (capped at 9990) against specialty 0 to 4.

## Knockout and the end

`KAW_checkKnockout`, the turn player first and the opponent only when the turn player was not knocked out: a creature at 0 HP gives its foe a win. With revive it comes back with the revive HP unless that win ends the duel; otherwise its whole stack goes to the discard pile, top first.

## The computer duellist

`DuelAi` (`CardDuelAi.hpp`) answers the pending decision with one of its legal moves. It plays the original's seven decisions (the requests of `runCpuDecisionTask` in `main/duel/cpu_decision.c`, the functions in `kawseg/cpu/`), and each deck's `cpu_style` switches their branches: place, attack, redraw and support, 0 to 3 each. It has its own random stream, so a duel's moves still replay without it. A move the rules refuse becomes a skip; with no skip, the first legal move (as the duel does when the place style gives no card).

| Decision | Phase | Source |
|---|---|---|
| Redraw | `Redraw` | `KAW_decideRedraw` (`kaw_cpu.c`) |
| Place | `Place` | the placement choice of `kaw_cpu_placement.c` |
| Points card | `ChargePoints` | the hand plan of `kaw_cpu.c`, then `KAW_chooseDpCard` (`kaw_cpu_placement.c`) |
| Evolve card | `PlayEvolveCard` | the evolve-card plan in `kawseg/cpu/` |
| Evolve target | `EvolveTarget`, `Evolve` | the evolve target check in `kawseg/cpu/` |
| Attack | `Attack` | `KAW_chooseAttack` (`kaw_cpu_attack.c`) |
| Support card | `DefenderSupport`, `AttackerSupport` | `KAW_chooseSupportCard` (`kaw_cpu_attack.c`) |

**Look-ahead** (`KAW_simulateBattles`, `kaw_cpu.c`). For each of its attacks (only the chosen one once it has chosen), each of its support slots (the four hand slots without evolve cards, and slot 4: the card already played or none), each of the foe's slots and each foe attack, it runs a quiet battle on a copy of the table and keeps both HP after it. The computer reads the foe's hand for this, as the original does. An attack's outlook: *always wins* when every battle knocks the foe out, *can lose* when some battle knocks the computer out without a knockout of the foe, else *safe*. It also adds up the HP each side keeps.

**Redraw.** Never with an empty deck. With no active creature: yes with no creature in hand; no with a first-level one; no when the hand has two creatures or more and an evolve card it can use (plus points with 20 points and a second level in hand; free with a second and third level of one specialty in the deck; same level with 20 or 40 points and two hand creatures of that level; always). With an active creature: no when an evolve card fits (plus points with the next level in hand; skip level from the first level with a third level in hand; free with no stat penalty and the next level of its specialty in the deck; same level with a stronger hand creature of its level; always). Then, only when the foe needs one more win and the computer has no recovery card (or the foe holds a voiding card and its creature voids support), and no hand creature is ready to evolve, the redraw style decides. Redraw style: 0 redraws while the deck holds at least three cards per win still needed, 1 four, 2 one time in three, 3 never without an active creature and always with one.

**Place.** A partner card first. Otherwise the lowest level present in hand (the armor level only when it is the only card of it). Place style 0 and 1 narrow the cards of that level: at the first level the most armor cards of its specialty in hand, then the most cards of its specialty in the deck, then no support effect; at higher levels the fewest of its specialty in the deck, then no other card of its specialty in hand (this step never narrows, as in the original), then no support effect, then the highest evolve cost. A random pick ends a tie. Style 2 picks at random, style 3 leaves the duel's first creature.

**Hand plan.** Once a turn, before the points card (step 11 of the turn), each hand creature that is one level above the active one (the first level counts as the armor level; the armor level never evolves this way) and of the active specialty is *ready* when the points cover its cost or another hand creature's points cover what is missing, else *short*. Then each evolve card in hand is matched with each hand creature (unless a creature is already ready for the second level): plus points with 20 points off the cost; skip level from the first level to a third of the same specialty; free with no stat penalty; same level when it has battled and is weaker than the card or penalised; devolve with an evolved stack under 300 HP; always to a higher level; armor up and armor down from the armor level (armor up to a second level under 300 HP or a third). A match makes the creature ready with that card. With no match, a spare copy of an evolve card is marked to be thrown away. The computer aims for the last ready creature, else the last short one.

**Points card.** The points still missing: 50 (60 at the armor level) minus the points, or what the aimed creature needs; nothing when nothing is missing. Of the hand creatures with points (not the aimed one), place style 0 keeps the lowest points that still cover the need, then the highest points, then a lone card of its specialty, then the active level, then cards with a support effect, then a random one; style 1 skips the points with a first-level creature and fewer than two hand creatures, then lowest, lone specialty, support effect, highest, active level, random; style 2 picks at random; style 3 charges nothing.

**Evolve card and target.** It plays the first marked evolve card, and evolves into the aimed creature when the played card's rule fits (plus points: the next level with 20 points more; skip level: first to third of the same specialty with the points; free: no stat penalty, the next level of the same specialty; same level: the same level with the points; the others always) or, with no card, when the points cover the cost. Without a fit it skips (an evolve card on the table is then discarded).

**Attack.** One *always wins* attack is taken; among several, a weighted pick (circle 2, triangle 3, cross 5). Else one *safe* attack is taken. Else, unless the attack style is 2, half the time the attacker takes the attack that keeps it the most HP and the defender the one that leaves the foe the least, when no two attacks tie on it. Else a weighted pick among the safe attacks, or any attack at random.

**Support card.** Each slot scores its battles with the chosen attack against the foe's played card (or every foe slot when the foe has played nothing): knockouts, survivals, losses and the HP totals. With a knockout: the only one; else a discard-pile card that knocks out (while the foe has a deck); else the most own HP among the knocking-out cards; else nothing new when the played slot knocks out; else a random knocking-out card. With survivals, support style 0: a surviving discard-pile card, else the one that leaves the foe the least HP, else a random survivor when the deck runs short of two cards per win still needed (or one win from the end against a foe with none), else the deck's top card; style 1: the most own HP, then the least foe HP, then a voiding card when the foe's next card is a recovery or discard-pile card; style 2 random. When every card loses: style 0 tries a discard-pile card (unless one win from the end), the least foe HP, the deck's top card while the deck holds two cards per win still needed, then a random loser; style 1 the least foe HP, then a discard-pile card. Whatever is left picks at random among the deck's top card, nothing and the four hand slots. Style 3 plays nothing in these cases.

**Skill.** `AiSkill.mistakePercent` is the chance that a decision is a random legal move instead (never taking an evolve card back). `AiSkillTiers` holds the design's three tiers: 0 random moves, 1 a mistake one time in four, 2 every decision by the styles. The tests play the third tier against the first: it wins at least 30 of 40 duels (179 of 200 when measured).

## Fixes of the original

- Actions 28 and 29 lost the discarded support cards (the disc discarded card -1); here they go to the discard pile.
- Action 31 returned the foe's cards to the card player's own deck; here they go back to the foe's deck.
- The computer's support choice read past the hand (a fifth hand slot, and a random scan past its score table when every card loses); here the played slot plays no new card and the scan wraps round.
- Three of the computer's support filters cleared the wrong mark and did nothing (the most own HP among survivors, the least foe HP among losing cards); here they filter.
- The points card's highest-points step skipped the card at deck position 0, the place scores counted support effects from unset memory, and a support choice that answered nothing left an older result in place (read as a card); here none of these happen.

## A duel against the computer

`Match` (`CardDuelMatch.hpp`) puts a `Duel` and a `DuelAi` together: the player decides one side, the computer plays the other. `Match::start` shuffles and lets the computer play up to the player's first decision; `Match::play` takes one of the player's legal moves (`Match::moves`, only that side's, also in the attack phase where the duel lists both) and plays the computer's moves up to the player's next decision. Each move comes back as a beat (the move, its events and the duel right after it), so a screen plays them back in order. The computer draws its own numbers apart from the duel's, so the same seed and moves replay the same match. `concede` ends it lost.

## Building a deck

`CardDeck.hpp` says what a deck of the player's own may hold. The numbers are data: `parseCardDeckRules` reads `rules/<id>/card_deck.yaml` (schema `ruleset_card_deck.schema.json`). `DeckRulebook` joins them with the card pack and the cards a save owns.

- **Can it duel?** `check(deck)` returns the first thing in the way (`DeckFault`) with the card and the number a screen needs to say it: copies the save does not own or the pack does not have, more than 4 copies of a card, cards over 30, cards missing, no creature card. Any creature can be placed on the field from the hand, whatever its level, so one is enough.
- **Can one more join?** `checkAdd(deck, card)` refuses a copy past the limit, past the ones owned, or in a full deck.
- **Marked places.** A deck may name cards the save sold or the pack lacks. They stay in the deck, `missing(deck, card)` counts them, and they keep it from a duel until they are taken out.
- **Filling the free places.** `complete(deck)` never takes a card out, and the same deck and cards always give the same answer. It adds one card at a time to the kind furthest from its share (`auto`: the four levels, options and evolve cards). Among creatures it follows the deck's own types, or the types with the strongest cards owned when the deck has none yet, and takes the strongest. Options that ask for another type, and evolve cards that need a plan, come last. It stops short when nothing else fits.
- **Goes well with.** `pairs(deck, card)` names up to 3 owned cards and why: what a creature evolves from, what it evolves into and options that ask for its type or raise its strongest attack; for an option or an evolve card, the creatures it works for. Cards already in the deck come first.

### The decks of a save

`DeckShelf` (`CardDeckShelf.hpp`) keeps up to 3 decks with their names and the one in use; the deck in use cannot be deleted. `packages/session: CardDecks` saves them in the section `card_decks`:

| Key | Meaning |
|---|---|
| `decks` | `name` (empty while the player has not named it) and `cards`, pairs of card and copies |
| `in_use` | the deck in use, from 0 |

The cards the duels play stay in `card_duel`, `deck`: `CardDecks::keep` writes the deck in use there when it can duel, and leaves the ones it had while it cannot. A save from before the section has one deck, the one its duels play, in use. A game from before the section leaves it aside and duels with that same deck. Both sections belong to a co-op guest's own save.

## Duels in the game

The session's `CardDuelAdapter` (`packages/session`) runs the card dispenser's duels: practice and three training levels.

| Piece | What it does |
|---|---|
| Rules (`rules/<id>/card_duel.yaml`) | The answer variable, the starter deck the dispenser lends, the practice opponent and its skill, and per training level a range of decks, a skill tier (0 random, 1 errs one time in four, 2 by the deck's styles) and the bits a win pays |
| Card pack | Read once from the mounted packs (`loadCardDuelData`); without it every duel stays locked |
| Save section `card_duel` | Per save: the collection (copies per card, at most 99), the deck (30 cards), duels and wins, whether the practice was won and the training wins per level. A save from before the duels reads as no cards |
| Routine 265 | The engine's own: the operand variable names the mode (0 practice, 1 to 3 training, 4 the deck builder). With the card pack it opens the `CardDuel` screen and the script waits; without it the answer is 0 at once |
| Answer | Written to the rules' result variable: 0 no card pack, 1 won, 2 lost, 3 left, 4 the deck was shown |

The first duel or deck view lends the starter deck: its 30 cards join the save's collection and become the save's deck. A save whose deck names cards the pack lacks (another disc version) plays the starter deck. A training win pays its level's bits; practice pays nothing.

## The duel screen

The game shows duels on the `card_duel` document (`apps/game/src/card_duel/`), one screen for the whole run that the card hub and the shop's machine share.

| Piece | What it does |
|---|---|
| `CardDuelPlay` | Holds a `Match`, the pages, the choices and the question, and turns each button into moves |
| `CardDuelChoices` | Where the cursor can stop in this stage (a card of the hand, an attack, the deck, the button) and where it is |
| `CardDuelQuestion` | The yes or no question over the table and its answer |
| `CardDuelPlan` | What each card of the hand can do in this stage and what the button leads to, read by trying the moves on a copy of the duel |
| `CardDuelPages` | The pages to read before the next choice (what the computer did, strikes, knockouts, the stage that opens), each with the board as it was |
| `CardDuelSight` | Every card in view, in the order the card panel turns them |
| `CardDuelPanel`, `CardDuelMenu` | The card shown up close, which turns to the others, and the menu over the duel |
| `CardDuelTable` | A duel or a deck, with the panel and the menu over it |
| `CardDuelLook` | The pack's pictures: art, table, card backs and portraits, with what the pack lacks left empty |
| `CardDuelPresenter` | Publishes the table as `card_duel.*` settings, from the player's side; the computer's attack stays hidden until the battle, past both supports, as in the original (`renderAttackChoiceIcons`, step 32) |
| `CardDuelScreen` | Routes `card_duel_action`, publishes after each one and keeps the result when a duel closes |
| `card_duel` document | `table_view.lua` draws the table, `turn_view.lua` the course of the turn, `panels.lua` what covers them and `card_face.lua` a card; the skins only change the finish |

A turn shows as three stages, Prepare, Evolution and Battle; steps with nothing to choose are skipped, and the button goes on to the next stage. It asks first when the stage still has a move.

| Key | Pad | What it does |
|---|---|---|
| Arrows | Left stick | Move between the cards, the attacks and the button |
| Enter, Space | South | Play the card, choose the attack, press the button, turn the page |
| 1, 2, 3 | | Attack with circle, triangle or cross |
| D | L1 | Put the card in DP |
| C | R1 | Change the hand |
| V | West | Look at a card, and at the others in view with the arrows |
| Esc | Back | Close what is open, else the duel's menu |

The pointer does the same: a click on a card, an attack, a pile or a button.

The settings (`side.0` is the player, `side.1` the computer):

| Settings | Meaning |
|---|---|
| `view`, `revision` | `closed`, `duel` or `deck`; a count that goes up with each change |
| `stage`, `step`, `turn`, `round`, `result` | The stage, the rules' step inside it, whose turn it is, its number and how the duel stands |
| `choosing`, `spot`, `spot.slot` | Whether the player chooses now, and where the cursor is |
| `button`, `goal` | What the button does (`next`, `attack`, `skip`, `blocked`) and what comes after |
| `can_charge`, `can_redraw`, `can_draw_support` | The moves with a key of their own |
| `notes`, `note.kind`, `note.side`, `note.card`, `note.value` | The pages left and the one shown |
| `ask`, `ask.yes`, `menu` | The question and its cursor, and the menu's cursor (-1 closed) |
| `details`, `detail.*`, `detail.index`, `detail.count` | The card panel, its card and its place among the cards in view |
| `table`, `wins_needed` | The table's picture and the rounds that win the duel |
| `side.<n>.hp`, `.hp_full`, `.hp_lost`, `.points`, `.wins`, `.deck`, `.discard`, `.hand`, `.choice`, `.first`, `.deck_id`, `.back`, `.portrait` | A side's numbers, its attack, whether it strikes first, its preset deck, card back and portrait |
| `side.<n>.attack.<k>`, `.attack.<k>.change` | An attack's value now, and how far it is from the card's |
| `side.<n>.active.*`, `.discard_top.*`, `.played.*`, `.points_card.<i>.*`, `.below.<i>.*` | Its cards on the table (`points_card.count` and `below.count` say how many) |
| `hand.<i>.*`, plus `.use`, `.useful`, `.charge`, `.evolvable`, `.divisor` | A card of the hand and what it can do now |
| `deck.<i>.*`, `cursor` | The deck shown card by card |

A card's own fields are `card` (its id, -1 for none), `kind`, `picture`, `level`, `specialty`, `hp`, `points`, `cost`, `attack.<k>`, `cross` and `effect`. Names and texts come from the pack's `duel_cards` text.

Pictures are the pack's: the illustration `duel/art/full/NNN`, else the disc's `duel/art/large/NNN`, else a plain frame. The rival's deck picks the table, the card back and the portrait in [`duel/seats`](../../formats/card-duel.md#the-table-s-look); without them the table is the engine's own and the card back's emblem stands in for the portrait.

## The deck builder

`CardDeckScreen` (`apps/game/src/card_deck/`) shows a desk of decks (`session::DeckDesk`) on the `card_deck` document. `CardDeckMenu` holds what the player looks at and turns buttons into changes, `DeckCards` sorts and filters, and `CardDeckSettings` publishes all of it as `card_deck.*` ([UI API](../../modding/ui-api.md)). An interface without that document keeps the deck shown card by card.

- **The cards owned**, two rows of five, each with how many the deck has of the ones it may have. The filters are the five types, options and evolve cards, the level and the order (health, strongest attack, level, number); with no type and no option asked for, every card shows.
- **The deck**, every card whole, with its copies behind it: creatures from the strongest, then options and evolve cards. The columns grow with the number of different cards, so that thirty of them still fit. Under it, the creatures of each level and type and what is missing in words.
- **The chosen card**, with its points, attacks and text, and up to three cards it goes well with.

Every change is kept at once. A deck may stay unfinished: it cannot be put in use, and one in use that loses a card leaves the duels with its last finished version. A click chooses a card; a second click puts it in or, in the deck, takes it out. The keys are in [the controls](../../architecture/controls.md).

| Opened from | Decks | Cards |
|---|---|---|
| The card machine, "My deck" | The save's | The save's collection |
| A pack just opened ([card_market](card_market.md#the-menu)) | The save's | The save's collection |
| The hub of the card mode | `card_decks.yaml`, next to the player's settings | Every card of the pack, up to the copies a deck may have |

## Where duels start

- **Card mode** (`--mode cards`): the `card_duel_hub` screen offers a quick duel (the deck in use, the starter one at first, against a random training deck), the deck builder and quit. Without the card pack the first two stay off.
- **Base game**: the Item Shop's card machine (script 219, section 0x33, patched by `story/patches/card_duel_219.lua`) asks "buy a card" or "card duel". The duel menu offers practice, training (easy, normal, hard) and the save's decks, in the builder, through routine 265, and says the answer: won, lost, left, or that the card game's disc is missing.

## Not yet

- Partner armor (armor-evolving a partner on placing, and the armor side of effects 5 to 7) and the special deck that moves partners to the bottom.
- The bonus and experience flags (`KAW_checkHandBonuses` and the creature bonuses of `kaw_bonus.c`) and the tutorial.
- A command-line AI-vs-AI simulator for balance runs (`card_duel_sim`).
