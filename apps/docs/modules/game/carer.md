# carer

The poop cleanup and the carer score (`dwe::game::carer`, `game` layer). **Engine improvement**: in the original nobody
picks up the partner's poop. It is the option `poop_cleanup`, on by default; off, the game is the original's. The rules
for the player are in [Poop cleanup](../../reference/poop-care.md).

The module is pure: it depends on `core`, `assets` and `ruleset`, draws nothing and keeps no clock. The session
(`PoopCareAdapter`) feeds it the game's events and saves its record; the game (`apps/game`, `FieldCare`) draws the bins,
the prompts and the HUD.

## Rules

`parseCarerRules` reads the ruleset's `poop_care` section (`rules/original/poop_care.yaml`, schema
`ruleset_poop_care.schema.json`): the kit item, the bag's size, the points, the levels (score, prize, bag size, title,
praise and gift chances), the clean streaks, the rare items by weight, the praise's reach, variants, daily gifts and
maps, and the achievements' counts and rewards (`achievements.rewards`: each achievement's prize, with the same fields as a
level's: items, gifts, bits and happiness; an unknown achievement id is refused).

`parseTrashBins` reads `field/trash_bins.yaml` (schema `field_trash_bins.schema.json`, key `field_trash_bins` of
`pack.yaml`): the default model and the bins, each with an id, its own model if it has one, its maps, a position in the
original's axes, a facing (0 to 4095) and whether it is one of File City's (for Clean City).

## The record

`CarerRecord` is everything the save keeps: score, bag, piles scooped, the kit given, the last level claimed, the
achievements, the bins used, the bags emptied in File City, the partner's own piles on the ground (map, tile and game
minute), the clean streak, the partner's life awards, the legacy list, the day's praise and gifts, and the state of its
own random sequence. It starts from the playthrough's seed (`newRecord`), so its draws never move the game's other
random numbers.

## Operations

- `noteDropped`, `scoop`, `throwAway`, `endDay` and `endLife` change the record and return an `Outcome`: the points
  (what the score really moved, never below 0), the achievements unlocked, a streak reached and whether the bag is full.
- `claimLevels` and `claimStreak` give each prize once: fixed items, gifts and bits. `achievementReward` gives an
  achievement's prize, or nullptr when the rules give it none.
- `drawGift` tries a missing card, then an evolution item of a species never raised, then a rare item by weight; what
  it draws leaves the `GiftPool` the adapter built.
- `meetResident` decides whether a recruited resident praises the player (never at the first level, once a day per
  resident) and whether a gift comes with it (one per resident, `gifts_per_day` in all).
- `levelOf`, `levelProgress`, `bagCapacity` and `hasTitle` answer the HUD; `achievementProgress` gives a counted
  achievement's count and goal (capped at the goal) for the achievements screen.

## Session and game

- `PoopCareAdapter` (packages/session): save section `poop_care` (an older save reads it as missing and starts at 0),
  the kit on the first pile left on the ground (into the item keeper when the bag has no room), the prizes into the bag,
  the cards into the album, the bits into the wallet, +5 happiness per level, each achievement's reward on unlock (an
  achievement held without it, from a save before the rewards, gets it once on load: `CarerRecord::rewarded`), the day's
  end penalty, the co-op flag (a pile of another player's partner counts for Good Neighbour), and `gifts().sellsInShop`
  for the shops' extra stock (`StoryStock::setExtra`, `StockTriggers::stocksExtra`).
- `FieldCare` (apps/game): the scoop and throw prompts, the crouch on the ruleset's pickup clip, the bins drawn with
  `setProps` and made solid on each map entry, the residents met in File City (the city's NPCs are story copies of the
  species, like `eand` for Andromon, matched to the resident by name), and the `poop_care.*` settings the `carer`
  namespace of the UI API reads (screens `care_hud` and `care_achievements`, the pause menu's Carer entry and the carer
  bar on the partner page). A notice hides while a menu or another screen is open, with its time stopped, and comes
  back when it closes (`CareToasts::setCovered`).
- Medals: `MedalsAdapter::attachCarer` feeds the award kind `carer_level` (the carer level, 1 for the first, 0 while
  the cleanup is off); the pack's medal `game:master_carer` (`data/medals.yaml`) asks for level 5 and stays secret
  until then.
- Co-op: a guest's scoop is asked of the host like an eat (`PileAction::Scoop`, protocol 17); the host grants the first
  and refuses the second, so a pile is never taken twice.

## Tests

- `dwe_carer_tests`: the pack's rules and bins against their schemas and as documented; bad values; scoring and the fast
  bonus; the bag of 5 and of 10; levels and progress; each prize claimed once; gift fallback and seeded draws; the day's
  end penalty and cap; every achievement and the pack's reward for each; legacy; praise and gift caps and the chance by level.
- `dwe_session_tests` (`poop_care_adapter_tests.cpp`): the kit once; the shop's kit; scooping and the first achievement's bits; a bin; the day's end;
  save round trip and an older save; an older save's achievements paid once on load; off is the original.
- `dwe_inventory_tests` (`shop_tests.cpp`): an extra item is in stock, and bought, only while stocked.
- `dwe_coop_tests` and `dwe_game_tests` (`coop_poop_piles_tests.cpp`): the scoop round trip, and two players scooping
  one pile, the host granting the first and refusing the other.
