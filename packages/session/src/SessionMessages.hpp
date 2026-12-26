#pragma once

#include <CoreMessage.hpp>

#include <string_view>

// The error and log messages of the session, as std::format templates for core::formatMessage.
namespace dwe::session::messages {

using core::formatMessage;

// The session's ruleset sections.
inline constexpr std::string_view NewGameSectionText = "the new_game section";
inline constexpr std::string_view TamerSectionText = "the tamer section";
inline constexpr std::string_view StatsText = "stats";
inline constexpr std::string_view NegativeValue = "{} cannot be negative";
inline constexpr std::string_view NotPositive = "{} must be more than zero";
inline constexpr std::string_view InFile = "{}: {}";
inline constexpr std::string_view LevelLimitsReversed = "level_min ({}) is above level_max ({})";
inline constexpr std::string_view StartLevelOutside =
    "tamer_level {} is outside the tamer section's {} to {}";
inline constexpr std::string_view ItemUseSectionText = "the item_use section";
inline constexpr std::string_view NeverTakenRule = "item_use refusal.never_taken";
inline constexpr std::string_view DisciplineCheckedRule = "item_use refusal.discipline_checked";
inline constexpr std::string_view FixedLevelRule = "item_use refusal.fixed_level_evolutions";
inline constexpr std::string_view MealsRule = "item_use meals";
inline constexpr std::string_view ItemText = "item";
inline constexpr std::string_view FixedLevelText = "a fixed-level evolution item";
inline constexpr std::string_view PartnerMovesSectionText = "the partner_moves section";
inline constexpr std::string_view MoveSlotOutside =
    "move position {} is outside the species' list of {}";
inline constexpr std::string_view NotSpeciesSlots = "{} must map species ids to move positions";

// Setting up a session.
inline constexpr std::string_view NoFiles = "a session needs the packs";
inline constexpr std::string_view RulesetFailed = "ruleset '{}': {}";
inline constexpr std::string_view SpeciesFailed = "the species tables: {}";
inline constexpr std::string_view SaveSettingsFailed = "save/settings: {}";
inline constexpr std::string_view NewGameStatsFailed = "data/new_game_stats: {}";
inline constexpr std::string_view UnknownStartSpecies = "new_game: partner '{}' has no raise row";
// The randomized run starts with another partner (the original, the randomizer's).
inline constexpr std::string_view RandomStarter = "randomizer: the starter {} is {} in this run";

// Saving and loading.
inline constexpr std::string_view NoStorage = "this session has no save storage";
inline constexpr std::string_view NoPartner = "no game is running: start a new game or load one";
inline constexpr std::string_view LoadFailed = "loading {}: {}";
inline constexpr std::string_view SaveFailed = "saving {}: {}";
inline constexpr std::string_view AutosaveFailed = "autosave: {}";
inline constexpr std::string_view Autosaved = "session: autosaved to {}";
inline constexpr std::string_view AutosaveNoFreeSlot =
    "session: autosave skipped: the playthrough has no slot and every slot holds another game";
inline constexpr std::string_view RecoveryNotDropped = "session: an old recovery point stays: {}";
inline constexpr std::string_view AutosaveWaitsForCare =
    "session: the autosave waits for the care scene or the fainted partner's wake to end";
inline constexpr std::string_view SaveWaitOver =
    "session: saves waited {:.0f} s for a care scene or a wake; they no longer wait for it";
inline constexpr std::string_view RulesChanged = "session: ruleset revision {} read";
inline constexpr std::string_view RulesRefused =
    "session: the ruleset's new values cannot be used, the old ones stay: {}";
inline constexpr std::string_view RebirthFailed = "session: the partner could not be reborn: {}";
inline constexpr std::string_view NotSleepy = "the partner is not sleepy";

// The session's save sections.
inline constexpr std::string_view ClockStateText = "the clock state";
inline constexpr std::string_view TamerStateText = "the tamer state";
inline constexpr std::string_view FieldStateText = "the field state";
inline constexpr std::string_view RandomStateText = "the random state";
inline constexpr std::string_view ModeStateText = "the mode section";
inline constexpr std::string_view RandomizerStateText = "the randomizer section";
inline constexpr std::string_view NotARunSeed = "'{}' is not a randomizer seed";
inline constexpr std::string_view NotALearnChance =
    "'{}' is not a learning chance: original, 25, 50, 75 or 100";
inline constexpr std::string_view UnknownBattleSystem =
    "'{}' is no battle system (classic or folder)";
inline constexpr std::string_view NotAFraction = "'{}' is not a fraction of a frame";
inline constexpr std::string_view NotARandomState = "'{}' is not a random state";
inline constexpr std::string_view MissingRandomKey = "the random state has no '{}'";

// The evolution adapter.
inline constexpr std::string_view EvolutionNeedsTables =
    "the evolution adapter needs the packs or its tables";
inline constexpr std::string_view EvolutionNotRead = "the evolution rules have not been read";
inline constexpr std::string_view EvolutionNotApplied =
    "evolution: the partner could not become '{}': {}";
inline constexpr std::string_view UnknownEvolutionForm = "evolution: no form '{}' in the tables";
inline constexpr std::string_view UnknownEvolutionMap =
    "evolution: the special evolution to '{}' asks for map '{}', which is no map of data/maps: the rule never holds";

// The inventory adapter.
inline constexpr std::string_view InventoryNeedsTables =
    "the inventory adapter needs the packs or its tables";
inline constexpr std::string_view InventoryNotRead = "the inventory rules have not been read";
inline constexpr std::string_view SavedStackDropped =
    "inventory: the save names item '{}', which no pack mounted has: its stack of {} is set aside "
    "until it is back";
inline constexpr std::string_view UnknownStartingItem =
    "bag.new_game_items: item '{}' is not in data/items";

// The battle adapter and the partner's moves.
inline constexpr std::string_view PartnerMovesStateText = "the partner's moves";
inline constexpr std::string_view EquippedCount =
    "the partner's moves have {} equipped positions, not {}";
inline constexpr std::string_view BattleNeedsTables =
    "the battle adapter needs the packs or its tables";
inline constexpr std::string_view BattleNotRead = "the battle rules have not been read";
inline constexpr std::string_view BattleWithoutBag =
    "the battle adapter has no inventory to throw items from";
inline constexpr std::string_view NoMoveTable = "the ruleset names no {} table";
inline constexpr std::string_view UnknownPartnerSpecies =
    "battle: the partner's species '{}' is not in data/digimon";
inline constexpr std::string_view UnknownPartnerMove =
    "species_extra: {}'s partner_moves names '{}', which is not in the moves table";
inline constexpr std::string_view VersusUnknownSpecies =
    "versus: the partner '{}' is of a species '{}' this content does not have";
inline constexpr std::string_view VersusUnknownMove =
    "versus: the partner '{}' brings a move '{}' this content does not have";
inline constexpr std::string_view VersusStatOutside =
    "versus: the partner '{}' has a {} of {}, outside {} to {}";
inline constexpr std::string_view VersusNotRead = "versus: the ruleset has no versus rules";
inline constexpr std::string_view MovePlaceOutside =
    "battle: place {} is not one of the {} equipped places";
inline constexpr std::string_view MoveNotLearned = "battle: the partner has not learned '{}'";
inline constexpr std::string_view NoMoveAtSlot = "battle: '{}' has no move at position {}";

// The game events mods handle (GameHooks, ModScripts).
inline constexpr std::string_view GameEventFailed = "mods: the event {} could not be fired: {}";
inline constexpr std::string_view ModScriptsNoVm =
    "mods: the game has no script VM, so no mod script runs and no game event is fired";
inline constexpr std::string_view ModScriptFailed = "mods: {}'s {} failed: {}";
inline constexpr std::string_view ModScriptRan = "mods: ran {}'s {}";

// The story state (StoryAdapter).
inline constexpr std::string_view StoryNewGame = "story: a new game starts with {} triggers set";
// A trigger data/new_game_story does not know at the new game's start, besides the first partner's
// raised one.
inline constexpr std::string_view StoryUnknownAtStart =
    "story: trigger {} is not known at the new game's start (data/new_game_story); it starts clear";
inline constexpr std::string_view StoryMissingInSave =
    "story: the save has no story section (made before it existed); the story starts as a new game's";
inline constexpr std::string_view FixedFightTriggerDropped =
    "story: trigger {} (a fight that cannot be fled) holds only while its script runs: the save "
    "leaves it clear";
inline constexpr std::string_view StoryRaisedFromSave =
    "story: {} raised species of the evolution section raise their triggers";
inline constexpr std::string_view StoryRaisedUnnumbered =
    "story: species number {} has no raised trigger (0x200 plus a number below {})";
inline constexpr std::string_view StoryDocumentFailed = "story: {}";
// No digimon table to number the first partner by (the species), so its raised trigger stays clear.
inline constexpr std::string_view StoryPartnerUnnumbered =
    "story: partner '{}' has no number in the digimon table; its raised trigger stays clear";
inline constexpr std::string_view StorySectionText = "the story section";
inline constexpr std::string_view StoryApiFailed =
    "story: the story API could not be published: {}";
inline constexpr std::string_view StoryTicksPerFrame =
    "ticks_per_frame is {}, and a frame of the original takes 1 to {} engine ticks";
inline constexpr std::string_view StoryVariableMax =
    "variable_max is {}, and a story variable holds 1 to {} at most (one byte)";
inline constexpr std::string_view StoryRunnerKept =
    "story: ticks_per_frame or the flow keys changed while a script runs; the new values apply to "
    "the next game";
inline constexpr std::string_view StoryNumberOutside = "{} is {}, outside 0 to {}";
// The story section's capacity for mods (#97).
inline constexpr std::string_view StoryCapacityText = "the story section's capacity";
inline constexpr std::string_view StoryRoamingRaresText = "the story section's roaming_rares";
inline constexpr std::string_view StoryRoamingRareText = "a roaming_rares roll";
inline constexpr std::string_view RoamingRareRollTuned =
    "[mod:story] roaming rare roll of script {} section {:#04x} at {}%";
inline constexpr std::string_view StoryExtraRaisedText = "the capacity's extra_raised";
// The extra raised range (its first and last trigger) is not within the extra triggers (the first
// and last of those).
inline constexpr std::string_view StoryExtraRaisedOutside =
    "extra_raised takes triggers {} to {}, and must lie in the extra triggers, {} to {}";
// The rules changed the state's capacity (triggers, variables, extra raised species).
inline constexpr std::string_view StoryCapacity =
    "story: the state holds {} triggers and {} variables, {} extra raised species";

// The story lock (story_lock.hpp).
inline constexpr std::string_view StoryLockSectionText = "the story_lock section";
inline constexpr std::string_view StoryLockStageText = "a story_lock stage";
inline constexpr std::string_view StoryLockMapsText = "a list of map patterns";
inline constexpr std::string_view StoryLockExitsText = "a stage's exits";
inline constexpr std::string_view StoryLockSectionsText = "a stage's sections";
inline constexpr std::string_view StoryLockEmptyText = "the text is empty";
inline constexpr std::string_view StoryLockBadPattern =
    "map pattern '{}' has a '*' that is not its last character";
inline constexpr std::string_view StoryLockStageTwice = "stage '{}' is defined twice";
inline constexpr std::string_view StoryLockNoStage = "active_stage '{}' is none of the stages";
inline constexpr std::string_view StoryLockReservedStage =
    "a stage cannot be called '{}': that name opens everything";
inline constexpr std::string_view StoryLockUnknownStage =
    "story stage '{}' is none of the stages of {}";

// The story's Lua host (story_lua.cpp).
inline constexpr std::string_view NoStoryModule = "no pack has the story module {}";
inline constexpr std::string_view NoStorySection =
    "script {} section {} is outside the ids of story sections, 0 to 65535";
inline constexpr std::string_view WaitWithoutStoryWait =
    "the section waited on something that is not a story wait";
inline constexpr std::string_view BadSectionReturn =
    "a section returns story.ENDED or nothing, and this one returned another value";
inline constexpr std::string_view StoryModuleOutdated =
    "story module {}: its first line is not '{}{}: ...': content extracted by an older dwx; run dwx "
    "extract again";
inline constexpr std::string_view NoStoryModules =
    "story: no pack has story modules; no story section can run";
inline constexpr std::string_view TooManyStoryTasks =
    "the section started more than 256 routines that ended in the same frame";
inline constexpr std::string_view NoSceneOrders =
    "story: the scenes' orders need the routines, the battles and the partner's scenes";
inline constexpr std::string_view StoryPatchFailed = "story patch {}: {}; it is left out";
inline constexpr std::string_view StoryPatchNoScript =
    "story patch {}: `script` must be a script id, 0 to 65535; it is left out";
inline constexpr std::string_view StoryPatchBadSection =
    "story patch {}: section {} is outside 0 to 65535; it is left out";
inline constexpr std::string_view StoryPatchEmpty =
    "story patch {}: `sections` and `rewrites` have no function under an integer key, and `faces` "
    "none under a name; it patches nothing";
inline constexpr std::string_view StoryPatchLoaded = "story patch {}: script {}, sections {}";
inline constexpr std::string_view StoryFacingFailed =
    "story patches: faces.{} failed, and what faces by it goes round: {}";
inline constexpr std::string_view StoryPatchShadowed =
    "story patches: script {} section 0x{:04x} runs {}; {} loses";
inline constexpr std::string_view StoryScenesOff =
    "[port:story] no story_scenes section: battles, scenes and routines are off";

// The story's sound slots (session_sound.hpp). A sound that cannot play stays silent.
inline constexpr std::string_view SoundNoMaps = "sound: no map table ({}); slot 8 stays silent";
inline constexpr std::string_view SoundNoSlot =
    "sound: slot {} holds no bank here; sound {} stays silent";
inline constexpr std::string_view SoundBankFailed =
    "sound: bank {} does not load ({}); it stays silent";
inline constexpr std::string_view SoundNotPlayed = "sound: {} does not play sound {}: {}";
inline constexpr std::string_view SoundOutOfRange = "no sound has that number";
inline constexpr std::string_view MusicFontFailed = "music: {} does not load ({}); it stays silent";
inline constexpr std::string_view MusicNoSource =
    "music: there is no source {}, they go from {} to {}; nothing plays";
inline constexpr std::string_view MusicSongFailed = "music: {} track {} does not play: {}";
inline constexpr std::string_view MusicTableFailed =
    "music: {} does not load ({}); the music modes and battles play no fixed songs";

// The canyon shop's improved job (shop_job_adapter.hpp).
inline constexpr std::string_view NoShopJob = "there are no shop job rules or no story";
inline constexpr std::string_view ShopJobLine =
    "[shop_job] job {}: a line with a perfect score of {}";
inline constexpr std::string_view ShopJobTurnLog =
    "[shop_job] customer {}: turn {} at level {}, profit {}, tally {}";
inline constexpr std::string_view ShopJobBonus =
    "[shop_job] bonus {}: place {} (0 bag, 1 item keeper, 2 nowhere)";
inline constexpr std::string_view ShopJobNoBonusItem =
    "the shop job's bonus item {} is not in the items";

} // namespace dwe::session::messages
