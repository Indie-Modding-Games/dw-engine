# Poop cleanup and carer score

An engine improvement: the player picks up the partner's poop with a bag and scoop, empties the bag into trash bins
and earns a carer score with levels, prizes, a clean streak, achievements and the praise of File City's residents. It
is the option `poop_cleanup` (row "Poop cleanup" in the Game tab, on by default; the Classic mode turns it off). Off,
the game is the original's. The numbers are in `rules/original/poop_care.yaml` of the game pack; the code is in
[`game/carer`](../modules/game/carer.md).

## The original

- **Verified** (createPoopPile, partner_impl.c): a pile goes on the tile in front of the partner (a random step when
  that one is taken), at most 16 per map and 100 in all. Each one adds to the virus bar unless the partner is Sukamon.
- **Verified** (handleWildPoop): pooping away from a toilet costs a care mistake, 10 happiness and 5 discipline; the
  piles stay on the ground.
- **Verified** (tickPoopDetection, handleEatingPoop): only Numemon and Sukamon do anything with a pile: near the player
  they eat it (HP, MP, weight, a chance to cure) and it leaves the ground.
- **Verified**: the player never touches a pile. The virus bar counts the poops, not the piles on the ground, so taking
  a pile away changes no counter.

The only change to the original with the option on is that a pile scooped up leaves the map (so Numemon and Sukamon
can no longer eat that one). The poop timers, the toilets, the care mistakes and the virus bar stay the same.

## The kit and the bins

- **Bag and scoop** (`game:poop_kit`, a key item): Jijimon hands it over the first time the partner leaves a pile on
  the ground. The shops also sell it for 100 bits while the bag lacks it. The bag holds 5 piles (10 at Master carer) and
  the HUD shows `n/5`.
- **Scoop**: next to a pile the action key shows «Scoop up» (the player crouches on the pickup clip). With the bag full:
  «The bag is full: find a bin».
- **Throw**: next to a bin with something in the bag, «Throw away» empties it.
- **Scoop key**: X (or the pad's d-pad down) does the same from further away: the nearest pile within 260 units
  (120 for the action key) or, with something in the bag, the nearest bin within 300 (170). The player turns to the
  pile and crouches; the bag's count pops in the HUD.
- **Field hint**: while the kit is owned and no prompt shows, a small arrow on a ring around the player points to the
  nearest pile on the map or, with the bag full, to the nearest bin. Each skin draws it in its own colours.
- **Tool slot**: the kit leaves the bag for its own slot on the player page, beside the rods, with its own icon
  (`icon_image` of `data/items`) and the bag's count under it. With more than four tools the slots page by four with
  arrows on both sides.
- The prompt stands over the pile or bin it is for. The press that scoops or throws does only that: it opens no
  co-op duel menu on the same frame.
- **Bins**: map objects in `field/trash_bins.yaml` (schema `field_trash_bins.schema.json`), drawn with our own model
  `props/trash_bin` (made by `packages/tooling/art/make_trash_bin.py`) and solid. Positions are in the original's axes. The rule
  is one bin per public toilet, right beside it: the bag goes where the partner goes. Each one stands against the
  toilet's wall, on a free cell that blocks no path or door, with its label toward the camera; never two on one screen
  and never out of the camera's reach. Areas without a toilet have no bin, and File City has only the one by its
  toilet, on every growth stage.

| Bin | Maps | Position (x, z) | Why there | City |
|---|---|---|---|---|
| `city_toilet` | File City, every stage (`twna01`..`twna13`) | −1750, −1850 | Against the right pillar of the town's public toilet, facing the plaza | yes |
| `native_forest` | `mayo01` | 350, −1350 | Against the toilet hut's right pillar, at the edge of the bushes | |
| `tropical_jungle` | `trop02` | −1050, 1050 | Against the right wall of the toilet booth, by its front corner | |
| `mt_panorama` | `miha04a`, `miha04b` | −2650, −550 | Against the right edge of the toilet's deck, clear of the clock in the corner | |
| `great_canyon` | `gcan09` | −1450, −650 | Against the cliff between the toilet door and the right crate | |
| `grey_lord_mansion` | `yaka15` | 250, 850 | Against the back wall between the toilet's door and the barrel | |
| `gear_savanna` | `gias08` | −750, −450 | Beside the «Public poo» building, against the striped fence | |
| `ancient_dino` | `koda00` | 850, 150 | Against the outhouse trunk, on the side of the path out | |
| `freezeland` | `frzl03` | 2850, −2250 | Against the front corner of the snowed toilet booth | |
| `geko_swamp` | `stic02` | 250, 1750 | Against the right wall of the toilet shack | |

A bin is one more line in `bins`: `{id, maps, position: [x, z], facing, city}`.

## Points and levels

| Action | Points |
|---|---|
| Each pile scooped | +10 |
| The partner's own pile, within 2 game hours of being left | +5 more |
| Each pile thrown into a bin | +5 |
| A full bag emptied at once | +15 more |
| Each of the partner's piles still on the ground when a game day ends | −5 (at most −20 a day) |

The score never goes below 0. The levels: Novice 0, Apprentice 100, Carer 300, Expert 700, Master carer 1500. The bar
is on the partner page (status), in a box under the page's panel, and shows for a few seconds in the HUD when points
change. Leaving the game for the title or the lobby takes the cleanup's HUD with it.

**Carer screen**: the pause menu's Carer entry (shown while the kit is owned; in the original's grid it shares a top row
with Fish) opens the list screen on its Carer section: the level with its bar to the next one, the next level's reward,
the clean streak with its next prize and the Master Carer medal. The partner page's status still opens it with the
next-tab key.

Each level's prize comes once (the save keeps the last level claimed), and the partner gets +5 happiness (never
discipline or stats, so no evolution is bought with it):

| Level | Prize |
|---|---|
| Apprentice | 2 Super recovery floppies, 2 Large MP floppies, 2 Omnipotents, 3 Sirloins and a missing card |
| Carer | 3 Portable potties, 1 Restore and an evolution item |
| Expert | 1 Super restore, a missing card and an evolution item |
| Master carer | 2 Super restores, a rare item, the bag of 10 and the title |

**Clean streak**: game days in a row ended with none of the partner's piles on the ground. 3 days: a rare item and 2
Super recovery floppies; 7 days: a missing card and a rare item; 14 days: an evolution item, a rare item and a Super
restore. After 14 the count starts again.

**Gifts** (prizes, streaks and praise) try in order: a card the album lacks, then an evolution item for a species never
raised, then a rare consumable from `rare_items` by weight. The draws use the cleanup's own random numbers, seeded from
the game's seed, so they never shift the original's.

## File City's residents

A recruited resident passed within 300 units in File City, outside or in its houses (maps `twna`, `twnb` and `room`),
may praise the player: never at Novice, then 25 / 40 / 55 / 70 % by level, once per resident per game day. A praise may
come with a gift (20 / 25 / 30 / 35 %): one per resident a day and two a day in all. The lines are generic templates in
the 9 languages (`poop_care.praise.<level>.<n>`, with the resident's species as `{name}`).

## Achievements

| Achievement | How |
|---|---|
| First Scoop | Scoop the first pile |
| Hands On | Scoop 10 piles |
| Sweeper | Scoop 50 piles |
| Cleanup Hero | Scoop 100 piles |
| Full Bag | Empty a full bag at once |
| Clean City | Empty the bag into the File City bin 10 times |
| Spotless Day | End a whole game day with none of the partner's piles on the ground |
| Good Neighbour | Scoop another player's pile (co-op) |
| Tidy Digimon (partner) | 3 spotless days in a row in this life |
| Always Clean (partner) | A life ended with every pile it left scooped |

Every achievement gives a reward, set in `achievements.rewards` of `rules/<id>/poop_care.yaml` as a prize (items,
gifts, `bits` for the player and happiness for the partner; never discipline or stats):

| Achievement | Reward |
|---|---|
| First Scoop | 50 bits |
| Hands On | 100 bits and a Portable potty |
| Sweeper | 300 bits and a Super recovery floppy |
| Cleanup Hero | 500 bits and a rare item |
| Full Bag | 50 bits and +2 happiness |
| Clean City | 200 bits and a missing card |
| Spotless Day | 50 bits and +2 happiness |
| Good Neighbour | 100 bits |
| Tidy Digimon | +5 happiness |
| Always Clean | +5 happiness and a Sirloin |

The partner's achievements belong to its life: on rebirth they go to the legacy list with the species. A toast shows
each unlock, followed by its reward; the card of the list names the reward too. Achievements held in a save from
before the rewards existed (the player's and the current partner's) get their rewards once, with their toasts, when the
save loads with the option on; the save keeps which rewards were given (`rewarded`). The list screen opens from the pause
menu's Carer entry or from the partner page's status with the next-tab key.

**Master Carer medal** (`game:master_carer`, the game pack's `data/medals.yaml`): given on reaching the last level,
through the medal condition `carer_level` (the carer level, 1 for Novice, 0 while the cleanup is off). It shows in the
collections like any pack medal, a secret with a hint until it is held, and the carer section has its row. With the
option off it is not in the collections at all (`option: poop_cleanup`).

The list screen follows the collections screen: the level, its score and bar and the score of the next level in a
strip at the top, with how many achievements are earned beside the heading; the Carer section, the player's, the
partner's and the legacy achievements as four tabs (Q / E switch them); the section's rows on the left, a held one with the medal
ribbon and a locked one dimmed under its shadow, and an achievement that counts something (piles, times, days)
with its count and, while locked, a short bar; on the right, the card of the row under the cursor with a bigger
ribbon, the description, the count over a full bar and the state, and for a legacy one the species and the life
that earned it. The arrows move, Esc closes it.

## Save and co-op

- The save keeps a `poop_care` section (score, bag, piles scooped, the kit, the last level claimed, the streak, the
  bins used, the bags emptied in File City, the achievements and the legacy). A save from before it starts at 0, with no
  format change.
- Co-op: the host decides each scoop, as with a partner eating a pile (protocol 17, `PileAction::Scoop`), so two players
  never take one pile; each player keeps their own score, bag and achievements. The crouch shows through the existing
  animation replication.

## Debug command

`carer_points("<n>")` (console and autotest scripts) adds n points to the carer score as a scoop would, with the level
prizes and toasts they reach; a negative n takes points off.

## Not done yet

- The Master carer title over other players' heads in co-op (it shows on the player's own partner page and in
  `carer.state().title`).
- Turning the option off inside a map leaves the bin's cell solid until the next map entry.
