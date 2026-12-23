# Medals, cups and cards

A pack can add medals and cups to the game's collections and give a card its own name and icon. All of it is data:
entries in `data/medals`, `data/tournaments` and `data/cards`, composed entry by entry like the other tables
([packs and ids](packs.md)). The base medals, cups and cards keep working exactly as before.

## Medals

A pack adds a medal to `data/medals` with a `<pack id>:<name>` id and no `index` (the engine numbers it). It needs
`name` and up to three `description` lines (text keys or plain text), and may carry a `picture` (an image asset id
shown in the medals grid) and an `award` list:

```yaml
medals:
- id: "my_pack:veteran"
  name: "my_pack.medal.veteran"
  description: ["my_pack.medal.veteran.1", "my_pack.medal.veteran.2", ""]
  picture: "texture/my_pack/veteran"
  award:
  - kind: tamer_level
    at_least: 5
  - kind: cups_won
    cups: ["grade_c", "my_pack:fire_cup"]
```

A secret medal carries `hidden: true` and may carry a `hint` (a text key or plain text): until it is held, the
collections screen names it `???`, shows only the hint in place of its lines and no condition rows.

A medal of an engine option carries `option` (the option's setting, such as `poop_cleanup`): while that option is
off the medal is left out of the collections screen altogether and never given, so the game stays as it was without
the option. The pack's own `game:master_carer` medal uses it.

A medal may climb `tiers` (up to four, lowest first) on the count of its first condition, which keeps counting past
its goal:

```yaml
  tiers:
    - {id: bronze, at: 10, tint: "#c08040"}
    - {id: silver, at: 50, tint: "#d0d8e0"}
    - {id: gold, at: 100, tint: "#f0c040"}
```

Each tier reached shows its own award notice (`collections.tier_reached.<id>`) and is kept in the save by medal id;
a save from before tiers has reached none and catches up on the next check. The card shows a bar per tier
(`collections.tier.<id>`) instead of the condition rows, and a held medal's picture takes the highest tier's `tint`.
The base texts name bronze, silver and gold; a pack with other ids brings both texts.

Every condition of the list must hold; the field checks them like the base medals and shows the same award notice. A
pack medal is kept in the save by id (the `collections` section), so a save made before the pack loads fine. The base
medals keep the ruleset's conditions (`rules/<id>/medals.yaml`) and their story triggers.

### Award conditions

| `kind` | Keys | Holds when |
|---|---|---|
| `moves_learned`, `species_raised`, `cards_held` | `first`, `end`, `at_least` | `at_least` of the numbers in [first, end) are learned, raised or held; all of them without `at_least`; `end` defaults to the ruleset's count |
| `stats` | `at_least` or `exactly`: `{hp, mp, offense, defense, speed, brain}` | each stat given passes the test |
| `money`, `year`, `fish_caught`, `cups_won_count`, `tamer_level`, `medals_held`, `carer_level`, `duel_cards` | `at_least` or `exactly` | the number passes the test (`carer_level`: the carer level, 1 for the first, 0 while the poop cleanup is off; `duel_cards`: the different duel cards, 0 without the card packs) |
| `story_variable` | `variable`, `at_least` or `exactly` | the story variable passes the test |
| `story_trigger` | `trigger` | the story trigger is set |
| `cups_won` | `cups` | every cup listed has been won |
| `game_cleared` | none | the story's ending has been seen |
| `difficulty` | `is` | the game is played on that difficulty (`easy`, `normal`, `hard`) |

## Cups

A pack adds a cup to `data/tournaments` with a `<pack id>:<name>` id, a `name` and a `grade`, and may add:

```yaml
tournaments:
- id: "my_pack:fire_cup"
  name: "my_pack.cup.fire"
  grade: "C"
  entry:                       # every list given must admit the partner; empty or absent admits anyone
    stages: [rookie, champion] # in_training, rookie, champion, ultimate, mega
    attributes: [vaccine]      # free, data, vaccine, virus
    specialties: [fire]        # fire, battle, air, earth, ice, mech, filth (the species' first)
    species: ["my_pack:ember"]
  days: [1, 2, 15]             # days of the schedule's cycle, or `every`
  banner: "texture/my_pack/fire_cup"
  arena: "model/stddat/e_togi"   # one of the ruleset's arenas by model id
  rivals: ["my_pack:ember"]
- id: "my_pack:rink_cup"
  name: "my_pack.cup.rink"
  grade: "B"
  game: curling                # battle (the default) or curling
  curling: { mode: free_for_all, teams: 4, rivals: [] }   # singles, doubles or free_for_all; 2 to 4 teams
  days: every
```

A pack cup's win is kept in the save by id. `rivals` are species ids; without them the rivals are drawn from the
city's residents as in a base cup. `arena` names one of the ruleset's arenas (`rules/<ruleset>/tournament.yaml`) by
its model id; an unknown one is logged and the city's arena is used. The base cups keep their entrants from the arena
scripts, their schedule and their won triggers; a pack may still rename one by writing its id.

### Entering a cup

When a pack adds cups, the arena counter's schedule shows a box under its grid with the next-tab key, styled
like the schedule in each look; without pack cups the schedule is the original's. It opens the
collections screen on its cups page, listing the added cups, with confirm to enter the one under the cursor; the
schedule hides while it is up and comes back when it closes. The
counter checks the cup against today and the partner: a base cup, a cup not held today, no partner or a partner its
`entry` rules do not admit leave the counter's line on the cup's card. An admitted cup runs at once, like a base cup
on its day: the bracket with the cup's banner, its rivals and its arena, as many wins as a base cup of the same grade.
Winning marks it won by id, and the medals whose `cups_won` lists it are awarded on the next free step. A cup entered
this way never touches the story's registration (trigger 37) or its result variable, so the base cups' scripts see
nothing; a partner already registered for a base cup is answered by the counter as before.

### Curling cups

A cup with `game: curling` is entered at the same counter and played on the curling rink with the original match
(the rules, the stones and the controls of [curling](../modules/game/curling.md)). After the counter takes it, the
player walks off to the rink (frzl17) and plays one match per meeting; each match shows a small panel with the cup's
name, the match number and the player's record, and after it the whole table shows for a few seconds with the next
rival or the result. Then the next match starts, or the player goes back to the arena counter's map. `curling.mode`
sets how the cup runs:

- `singles`: one match against each rival in turn (`teams` - 1 of them); the first lost match ends the cup. With
  `teams: 2` it is a quick match: one game, win or lose.
- `doubles`: each meeting is two matches and the points of both decide it; the first lost meeting ends the cup.
- `free_for_all`: a league. The player meets every other team once and the meetings between the other teams are
  rolled as the player's rounds go by; the table ranks meetings won, then points, and the cup is won only at the top.

A won curling cup is marked won by id and awards its medals as a battle cup does. A cup match never writes the story's
curling variables, so the rival's story match, its medal and its recruit stay as they were; the rink's own match
starts as before when the cup is not running. The rival on the ice is the original's (Penguinmon for odd rivals,
MetalMamemon for even ones).

## Cards

A card may carry its own `name` (a text key or text, shown in the card shop instead of the species' name) and `icon`
(an image asset id for the card list, instead of the cell of the shared sheet). A card's big picture is the asset
`card/<index>`: a pack replaces it by shipping its own file with that id. The number of cards stays as it is.

## The collections screen

On the pause menu's medals page, the next-tab key (or the prompt) opens the collections screen. Its medals page shows
every medal as a grid, held or dark, with the one under the cursor's picture, name and lines; a small gold mark tells
a pack's medal from a base one. A held base medal turns in 3D in the card, as on the classic medals page; a pack's
medal shows its picture. Its cups page lists every cup with a star for those won, when it is held (today or
tomorrow) and a rules card: banner, entry rules, the curling match and whether the partner may enter now. Left and
right change the filter (all, today, not won, added, curling); the cancel key closes it. The classic medals page stays as it is.

The card of a medal with an `award` list also shows how far each condition is, from the game
(`collections.medal.<n>.progress`, `kind=done/goal` comma separated): one condition as a row with its count and a
bar, several as a checklist whose marks fill as each holds; a held medal shows every row full and its tag says
"Earned". A number condition counts up to its `at_least`, a range one the numbers held, `stats` the stats that pass,
`cups_won` the cups won; the yes-or-no ones (`exactly`, a trigger, the ending, the difficulty) are 0 or 1 of 1. The
row names are the text keys `collections.goal.<kind>`. The base medals keep the ruleset's conditions and show no rows.

Each UI skin draws the screen in its own look, copied from its medals page: the original skin's blue-bordered box,
folder tabs and Medals Chart heading, the pixel skin's navy box with gold corners, the devvago skin's night-blue box
and the modern skin's dark panel (`ui/skins/<skin>/collections/`). The modern and devvago skins have no medals tab, so
there the screen opens from the arena counter only.

## What is not in yet

The rink has only the original's two opponents, so `curling.rivals` is read but not shown on the ice yet. A pack's
medal has no model of its own, so it shows its picture instead of turning.
