# collections

The collections' rules (`dwe::game::collections`, `game` layer): the award conditions of the medals packs add, and the
cups as the cup list reads them, with their entry rules, days, banner and curling match. It depends on `core` and
`assets` and draws nothing: the session gives the medals and keeps what packs add in the save, the game shows the
collections screen. What a modder writes is in [medals, cups and cards](../../modding/collections.md).

## Medal awards

`parseAwardConditions` reads a medal's `award` list; `awardHolds` checks it against `AwardFacts`, which the session
implements over the game (`session::MedalAwardFacts`). A list holds when every condition holds; an empty list never
does. The base medals keep the ruleset's conditions (`game::story::checkMedalConditions`) and their story triggers;
`session::TableMedals` only gives the medals that carry an award list, and keeps a pack's medal by id in the
`collections` save section (`session::CollectionRecord`). A save without that section loads with none held.

## Cups

`parseCupDefinitions` reads the composed `data/tournaments`: the base cups as before plus the optional `entry`, `days`,
`banner`, `arena`, `rivals`, `game` and `curling` keys. `admits` says whether a partner (stage, attribute, first
specialty, species) may enter; `listCups` lists the cups for a filter (all, today, not won, added, curling) with their
won mark and whether they are held today or tomorrow. A base cup's win stays its story trigger; a pack cup's is kept
by id. `entryRefusal` is the counter's answer to a pick (`CupRefusal`: a base cup, no rink for a curling cup, not held
today, no partner, not admitted) and `refusalKey` its line; `strengthCupOf` is the base cup a pack cup borrows its
rivals' strength and wins needed from (the first base cup of its grade).

## The collections screen

`apps/game/src/collections`: `CollectionViews` publishes the medals grid and the cup list while the `collections`
screen shows (settings `collections.medal.<n>.*` and `collections.cup.<n>.*`), and lists the cups again when the screen
reports another filter (`collections.cup_filter`). The screen opens from the pause menu's medals page; that page stays
as it was. At the arena counter, the schedule shows the next-tab key under the grid when a pack adds cups
(`tournament_schedule.pack_cups`), and `CounterCupList` opens it on the cups page in counter mode (`counter` argument):
confirm sends `collections_enter_cup`, the counter's refusal is published as `collections.notice` (with
`collections.notice_count` bumped), and an admitted cup closes the schedule and goes to
`StoryTournament::startAdded`, which runs it through `TournamentRun::begin` with the cup id.

The medal card reports `collections.medal` with the held base medal under the cursor; `MenuFigures` then draws the
pause menu's `MedalFigure` into `/runtime/medal-figure`, which the card lays over its art box as the classic medals
page does.

## Curling cups

`CurlingCupRun` (`CollectionsCurlingCup.hpp`) keeps a curling cup's table from its `curling` rules: the rival and leg
due, each match's scores (`matchOver`), the other teams' rolled meetings in a free-for-all (`settleOthers`, spread over
the player's rounds), `over`, `won` and the sorted `standings`. `apps/game/src/curling/cup/CurlingCupRunner` plays it:
the counter queues an admitted curling cup, the runner takes the player to frzl17 with the story's rink match held off
(variable 113 kept and restored), starts each match through `CurlingScreen::startCup` (`CurlingAdapter::beginCup`, no
story write), shows the table on the curling HUD (settings `curling_cup.*`) and takes the player back to the counter's
map, marking the cup won and awarding its medals on a win.
