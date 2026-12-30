# session

The game session: the library that joins the `packages/game` systems, which do not use each other, into a game that is
played and saved.

## Public files

- `BattleAdapter.hpp`: the battle system glued to the partner: its tables, rules, fighters and moves, and the battles it starts and ends.
- `BattleEffects.hpp`: the techniques' effect scripts in a battle, one copy per fighter and move.
- `BattleFighters.hpp`: the fighters a battle starts with: the partner, a visiting partner and a versus record's.
- `BattleMoveBook.hpp`: the partner's moves: the ones it learned and the four places it equips, saved in their section.
- `BattlePartnerForms.hpp`: what a ruleset's species patches change in a partner's fighter (the hidden content).
- `BattleRegistry.hpp`: the partners registered for versus battles, saved with the game (the save file's battleRegistrationData).
- `BattleRequests.hpp`: what a battle is started with: a tournament match's songs and a visiting partner.
- `BattleSpeciesRows.hpp`: the species rows the battles read, with the species patches of the ruleset.
- `BattleTables.hpp`: the battle's tables and rules as the ruleset gives them.
- `BirdTransport.hpp`: the bird transport the story opens.
- `CalendarAdapter.hpp`: the calendar's days and what each new day runs.
- `CardDecks.hpp`: the decks the player builds and the one in use (save section `card_decks`), and what a screen edits them through.
- `CardDuelAdapter.hpp`: card duels in a save: routine 265 for the card dispenser, the played duels (save section `card_duel`) and the rewards.
- `CardMarket.hpp`: the card shops by packs: the open shop, orders, spare copies and the collection's steps.
- `CardMarketRecord.hpp`: what a save keeps of the packs (save section `card_market`).
- `CardShop.hpp`: the card shop the story opens (CALL_ROUTINE 14).
- `CardsAdapter.hpp`: the player's cards: the `cards` rules, data/cards and the `cards` save section.
- `CityAdapter.hpp`: the city's prosperity, rebuilt from the recruit triggers.
- `CollectionRecord.hpp`: the medals and cups that packs add which the player holds, saved in the collections section.
- `CurlingAdapter.hpp`: the stones game the story starts.
- `DailyPickups.hpp`: the ruleset section of the daily ground pickups.
- `DiscardMenu.hpp`: the menu the story opens to pick an item from the bag.
- `EarnedEvolutions.hpp`: the ruleset section of the earned evolutions a pack adds.
- `EvolutionActions.hpp`: what changes the partner's form: the evolutions outside the periodic check.
- `EvolutionAdapter.hpp`: the evolution system glued to the partner: its checks, holds and actions.
- `EvolutionCatalog.hpp`: the evolution rules on their tables as the ruleset gives them.
- `EvolutionHold.hpp`: hold to cancel (the hold_to_cancel_evolution option, an engine improvement, off here).
- `EvolutionRecord.hpp`: the evolution state (the raised forms and what the rules remember) and the evolutions the UI has not shown.
- `EvolutionSources.hpp`: what the evolution checks read besides the partner.
- `FieldItemPickups.hpp`: takes the field's items into the bag.
- `FieldItemPlacement.hpp`: which item a script's spot or chest gets.
- `FieldItemsAdapter.hpp`: glues the field's ground items and chests to the bag and the story.
- `FieldItemsRules.hpp`: the field_items section: the ground items and the chests, and the field's sounds.
- `FishingAdapter.hpp`: the fishing of the fishing maps (main/fish.c, the FISH overlay).
- `FishingTackle.hpp`: the player's side of the fishing.
- `GameHooks.hpp`: fires the game events on the game's script VM; a no-op until bound.
- `GameSession.hpp`: one game session: the ruleset store, the clock, the partner, the save and the systems that plug in.
- `GameSystems.hpp`: the game's systems as adapters for SessionDesc::systems, in the order they tick.
- `GymAdapter.hpp`: the town gym's rules in the session.
- `GymFieldActors.hpp`: the actor ports of a course on the field.
- `GymFieldPorts.hpp`: a course's ports on the field and the session.
- `InventoryAdapter.hpp`: the inventory glued to the partner and the session: the bag, its items and their use.
- `InventoryBag.hpp`: the bag of the inventory section and its item effects.
- `ItemCatalog.hpp`: the items as the packs and the ruleset give them.
- `ItemKeeper.hpp`: the item keeper the story opens.
- `ItemTrader.hpp`: the item trader the story opens.
- `ItemUseRules.hpp`: the `item_use` section: how the partner takes the items it is given.
- `ItemsSetAside.hpp`: the stacks of a saved bag whose items no mounted pack has, such as a removed mod's.
- `LastSave.hpp`: the playthrough as it was last loaded or saved, and the recovery points that go past it.
- `MapHeadLineKeys.hpp`: the text keys of the MAPHEAD lines a menu of the story shows.
- `Notebook.hpp`: the island notebook, what the player knows of the goals the packs write in `data/notebook`.
- `NotebookTable.hpp`: those goals, their entries and the rules of their hints as the packs give them.
- `MapVisits.hpp`: the maps the player has stood on, for the island map.
- `MedalAwardFacts.hpp`: what a pack medal's award conditions read from the session's systems.
- `MedalsAdapter.hpp`: the medals the field gives and the notice they leave due.
- `MeritShop.hpp`: the merit exchange the story opens.
- `ModScripts.hpp`: the mods' scripts on the game's script VM (the story's).
- `MusicPlayer.hpp`: the original's music on the game's audio, its fonts loaded as songs first play.
- `NewGameInterview.hpp`: the new game's interview as data: questions, trait points and the grid that picks the first partner.
- `NewGamePlus.hpp`: what a New Game+ keeps from a cleared playthrough.
- `OnlineContent.hpp`: what two machines compare before they play together, and the stand-in for a species one lacks.
- `PackYaml.hpp`: reads and parses one YAML asset of the mounted packs.
- `PartnerItemUse.hpp`: giving the partner an item of the bag in the field.
- `PartnerMoves.hpp`: the partner's moves, as the original keeps them: the learned ones by move id.
- `PartnerRewind.hpp`: the save machine's partner extras (devolve and the rite of return) and their save section.
- `PartnerView.hpp`: what the partner UI and the tuning panel show of the partner.
- `PlayerCards.hpp`: the player's card collection and the `cards` save section it writes and reads; none without cards.
- `PlayerToolsAdapter.hpp`: the player page's tools: the tool box, its `player_tools` save section and the slots shown.
- `PoopAdapter.hpp`: the partner's poop piles around the world, as a session system.
- `PoopCareAdapter.hpp`: the poop cleanup and the carer score (the option poop_cleanup, on by default).
- `PoopCareCleanup.hpp`: the cleanup itself.
- `PoopCareGifts.hpp`: what the poop cleanup hands over: the bag and scoop, the gifts it draws from.
- `PoopCareRewards.hpp`: what the score's changes bring.
- `PoopCareSave.hpp`: the carer record (game::carer) and its `poop_care` save section; a save without the section starts at 0.
- `PoopCareTypes.hpp`: what the poop cleanup shares: its desc, its notices and its setup.
- `PoopPileStore.hpp`: the poop piles themselves, with the care rules' limits.
- `RareItems.hpp`: the rare items of the field (the option rare_items, off by default).
- `ResidentChallenges.hpp`: the resident challenges after the ending: a recruited resident sent out as a challenger each day.
- `SessionActivities.hpp`: what the partner does over hours of the clock: the sleep and the training courses.
- `SessionAudio.hpp`: the session's sound banks and music, silent without an audio device.
- `SessionAutosave.hpp`: the autosaves.
- `SessionCare.hpp`: the player's care commands to the partner and the partner's events.
- `SessionConstants.hpp`: the YAML keys, numbers and node builders several session sources share.
- `SessionDateJump.hpp`: a jump of the calendar the console asks for: the moment to go to and whether the partner lives it.
- `SessionDesc.hpp`: what a session is made from.
- `SessionEffectFixes.hpp`: the fixes of the original's effect scripts, applied as they are read.
- `SessionField.hpp`: the scene's field as the session sees it: its game time drives the clock, its map changes route.
- `SessionFieldFacts.hpp`: what the field's script warps read of the game, live.
- `SessionGameClear.hpp`: what the ending's save does to the game before its question.
- `SessionGuestClock.hpp`: a co-op guest's clock: it follows the world's (the host's) as it hears it.
- `SessionHostClock.hpp`: the world's clock as this game runs it.
- `SessionJukebox.hpp`: what the jukebox's owner says, as line numbers of its MAPHEAD section.
- `SessionMapHeadLines.hpp`: MAPHEAD's line tables, read from the listing and kept by a cache the systems share.
- `SessionMessages.hpp`: the error and log messages of the session, as format templates.
- `SessionMusic.hpp`: the original's background music on the game's audio.
- `SessionPackRecord.hpp`: the save section with the packs a game was saved with.
- `SessionPartnerLead.hpp`: co-op: how far the partner has lived past the world's clock.
- `SessionParts.hpp`: what a game session is made of: what its parts share.
- `SessionPerks.hpp`: the player level perks as the session applies them: the partner's regen and the new egg's lifetime.
- `SessionProgress.hpp`: the player's progress in the playthrough.
- `SessionRecords.hpp`: the tamer's record the story reads and changes.
- `SectionRules.hpp`: the rules a system reads from one optional ruleset section, and the system base that checks and
  reads them.
- `SessionRuleBook.hpp`: what the playthrough plays by: the ruleset store, its rules and the game mode.
- `SessionRules.hpp`: the session's own ruleset sections, `new_game` and `tamer`.
- `SessionSaveSections.hpp`: the session's save sections, each one part of the playthrough.
- `SessionSaves.hpp`: the playthrough's saves: the sections of the session and its systems.
- `SessionSharedClock.hpp`: who keeps a game's clock.
- `SessionSlotNames.hpp`: the save slots by name, as --list-saves writes them.
- `SessionSound.hpp`: the original's sound slots on the game's audio.
- `SessionState.hpp`: what a session keeps of the playthrough, which its save sections write and read.
- `SessionStoryDialogue.hpp`: the story's textboxes in a game session.
- `SessionStoryFlow.hpp`: the story's script flow orders: script changes, warps and map changes.
- `SessionStoryLua.hpp`: the story's Lua host: the `story` namespace and the orders it publishes.
- `SessionStoryMapEdits.hpp`: the changes the story's orders make to the map the field shows.
- `SessionStoryMotionApi.hpp`: the names of the story's scripted moves in the `story` namespace.
- `SessionStoryMusicApi.hpp`: the story's music orders, `set_bgm` and `stop_bgm`.
- `SessionStoryProps.hpp`: what the story's routines put on the field besides the map and its characters.
- `SessionStoryStageLink.hpp`: the story's scripted moves reach the field through the stage the app attaches (StoryFieldLink::attachStage).
- `SessionSystem.hpp`: a game system the session drives besides its core (clock, field, partner, save).
- `SessionVersusMatch.hpp`: the glue between an online versus series and the battles it plays.
- `SessionVersusSeries.hpp`: one machine's side of an online versus series.
- `SessionWorldClock.hpp`: who keeps this game's clock and how it advances each tick.
- `SessionYamlFields.hpp`: the field readers the session's sections share: bounded numbers, shop sounds and item counts.
- `ShopCounter.hpp`: the shop the story opens.
- `ShopJobAdapter.hpp`: the canyon shop's job, improved.
- `ShopStall.hpp`: a stall: a counter that only sells its own items, opened by a story patch.
- `SoundEffects.hpp`: the loaded effect banks and the sounds played from them.
- `SpeciesSoundBanks.hpp`: the sound bank folder of each species.
- `SpeciesSoundSlots.hpp`: the species banks of slots 3 to 7 and of the allies' slots.
- `StageSoundBank.hpp`: the bank of slot 8.
- `StoryAdapter.hpp`: glues the story (packages/game/story) to the session.
- `StoryAdapterPorts.hpp`: the story orders' view of the story's state.
- `StoryAddedMaps.hpp`: the story of the maps a pack adds, one Lua module per map.
- `StoryCoopShares.hpp`: which triggers and variables belong to one player rather than to the world co-op players share.
- `StoryFacings.hpp`: where the pieces of a map that face by a name look, as the packs' patches say.
- `StoryFieldLink.hpp`: where the story meets the field.
- `StoryFigures.hpp`: where the moved figures of every map stand, kept in the `figures` save section.
- `StoryGameOrders.hpp`: the story orders that change the game besides the story's own state.
- `StoryItem.hpp`: an item a story order names: the original's number or an item's id.
- `StoryKeyItems.hpp`: gives every co-op player the bags and key items of the shared story (the `story_items` section).
- `StoryLock.hpp`: the story lock: which part of the game is open, stage by stage.
- `StoryLuaCalls.hpp`: the helpers of the story's Lua orders: integer operands and the answer to the script.
- `StoryModules.hpp`: the story's Lua modules (story/NNN), their patches and a section a tool sent.
- `StoryNewGame.hpp`: how a new game's story starts.
- `StoryNpcContacts.hpp`: the field's NPCs as the story sees them.
- `StoryNpcs.hpp`: the story's NPC orders on the field's NPCs (packages/game/field npcs.hpp).
- `StoryPackState.hpp`: story state for packs beyond the original's: wide registers and the species that joined the city.
- `StoryParts.hpp`: what the story adapter is made of, each part pointing to the ones it needs.
- `StoryPatches.hpp`: the packs' patches of the story's sections (story/patches/), loaded the first time a section asks.
- `StoryPlayerRecord.hpp`: what the story keeps of the player's own record.
- `StoryReservations.hpp`: the story state each pack claims for itself: ranges of triggers, variables and wide registers.
- `StorySaveSection.hpp`: saves the story's state in the `story` save section and reads it back.
- `StorySceneRequests.hpp`: what the story's scenes ask the app to play.
- `StoryScenes.hpp`: the story's battles, partner scenes and routines.
- `StoryScripts.hpp`: the game's script VM and what runs in it.
- `StorySectionRules.hpp`: the `story` section of the ruleset.
- `StoryServiceOrders.hpp`: the story orders packs add: a town's services, a forced evolution, and a look at the mounted packs and at the pieces that face a place.
- `SystemParts.hpp`: the base of a system made of parts (evolution, inventory) that hands them out through `parts()`.
- `TableMedals.hpp`: the medals that carry award conditions, their tiers and goals, and where each medal is held.
- `TournamentAdapter.hpp`: a tournament the story starts: its tables, the run, the registration and its texts.
- `TournamentAdapterDesc.hpp`: what a tournament adapter is made from.
- `TournamentArenas.hpp`: the arenas the cups are fought on and the bracket the cup shows before each match.
- `TournamentLines.hpp`: the tournaments' texts.
- `TournamentLookups.hpp`: what the tournaments look up in the packs and the session: the map's cups and listing.
- `TournamentOutlook.hpp`: the cups of the whole cycle away from the counters: their days and what the player knows of each.
- `TournamentRegistration.hpp`: the registration at the counter and its reminder.
- `TournamentRun.hpp`: the tournament being fought.
- `TournamentTables.hpp`: the tournaments' tables and rules as the ruleset and data/stadium give them.
- `WeatherCare.hpp`: what the weather does to the partner's care: happiness under the weather it likes or dislikes, tiredness and sickness under long bad weather.
- `WeatherCrops.hpp`: what a farm script gives of an item after the weather of the last hours.
- `WeatherFishing.hpp`: the fish's bite chances under the weather where the player stands, given to the rod.
- `WeatherSeed.hpp`: the playthrough's weather seed.
- `WorldWeather.hpp`: the weather the rules read: the field's roll seen from the session, and the weather_effects section.

## Diagram

```mermaid
graph LR
  app[apps/game, apps/sim] -->|SessionDesc| session[GameSession]
  session --> parts[SessionParts: clock, field, partner, care, saves]
  session -->|ticks| systems[GameSystems]
  systems --> raising[raising: evolution, bag, battle, cards, fishing, tournament, poop]
  systems --> world[world: story, scenes, calendar, city, medals]
  systems --> services[services: shops, keeper, jukebox, trader, bird transport]
  services --> lines[MapHeadLineCache]
  world --> lines
  session -->|save sections| save[game save]
```

- Folder: `packages/session`; CMake targets: `dwe::session` (`apps` layer).
- Depends on: `assets`, `audio`, `battle`, `core`, `curling`, `evolution`, `field`, `fishing`, `gym`, `inventory`,
  `partner`, `ruleset`, `save`, `scene`, `script`, `story`, `tournament`, `weather`.
- Layout: `CMakeLists.txt` (the package and its dependencies, with `dwe_add_module`), `src/` (the public headers at its
  root, the story routines in `src/story_routines/`) and `tests/`.
- Documentation: [modules/apps/session](https://docs.project-folder.com/modules/apps/session).

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter session
packages/tooling/dev.sh test --filter session       # its tests (ctest label session)
packages/tooling/dev.sh test --filter ...session    # and those of everything that depends on it
```
