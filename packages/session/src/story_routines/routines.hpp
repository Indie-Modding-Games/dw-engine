#pragma once

#include <CoreError.hpp>
#include <StoryRoutines.hpp>
#include <StoryScenes.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <utility>

// The call_routine handlers, one file each (script_interp.c: scriptInstruction64to7E and
// tickScript, SCRIPT_OP_CALL_ROUTINE). A lane that adds routines adds its file here and one line
// to registerOpeningRoutines or its own group (_work/logs/p4-hist-s6/routine-api.md).
namespace dwe::session {

struct StoryScenesContext;
class GameSession;

// A routine that opens a screen and, when `waits`, holds the section until the app closes it.
core::Result<void> registerScreenRoutine(StoryScenesContext& scenes,
                                         game::story::RoutineNumber number, StoryScreen screen,
                                         bool waits);
// The operands of a screen request, read from the story when the routine runs.
using ScreenOperands =
    std::function<std::pair<std::int64_t, std::int64_t>(const StoryScenesContext&)>;
// A routine that hands the app a screen request and ends the section's frame without holding it.
core::Result<void> registerFrameRoutine(StoryScenesContext& scenes,
                                        game::story::RoutineNumber number, StoryScreen screen,
                                        ScreenOperands operands);

core::Result<void> registerDiscardItemRoutine(StoryScenesContext& scenes);
core::Result<void> registerMeritShopRoutine(StoryScenesContext& scenes);
core::Result<void> registerTradeShopRoutine(StoryScenesContext& scenes);
core::Result<void> registerTournamentRoutine(StoryScenesContext& scenes);
core::Result<void> registerShopRoutine(StoryScenesContext& scenes);
core::Result<void> registerStallRoutine(StoryScenesContext& scenes);
core::Result<void> registerJukeboxRoutine(StoryScenesContext& scenes);
core::Result<void> registerItemKeeperRoutine(StoryScenesContext& scenes);
core::Result<void> registerRemoveItemRoutines(StoryScenesContext& scenes);
core::Result<void> registerCardShopRoutine(StoryScenesContext& scenes);
core::Result<void> registerMoneyBoxRoutine(StoryScenesContext& scenes);
core::Result<void> registerCloseTextBoxRoutine(StoryScenesContext& scenes);
core::Result<void> registerTournamentScheduleRoutine(StoryScenesContext& scenes);
core::Result<void> registerObjectAnimationRoutine(StoryScenesContext& scenes);
core::Result<void> registerTournamentMedalRoutine(StoryScenesContext& scenes);
core::Result<void> registerVariableAtStartRoutine(StoryScenesContext& scenes);
core::Result<void> registerEggBoxRoutine(StoryScenesContext& scenes);
core::Result<void> registerShopTallyRoutines(StoryScenesContext& scenes);
core::Result<void> registerShopOverlayRoutine(StoryScenesContext& scenes);
core::Result<void> registerSmokeEffectRoutine(StoryScenesContext& scenes);
core::Result<void> registerAnimationLoopRoutine(StoryScenesContext& scenes);
core::Result<void> registerNewGameMenuRoutine(StoryScenesContext& scenes);
core::Result<void> registerForgetMovesRoutine(StoryScenesContext& scenes);
core::Result<void> registerSaveMenuRoutine(StoryScenesContext& scenes);
core::Result<void> registerClearSaveRoutine(StoryScenesContext& scenes);
core::Result<void> registerGymRoutines(StoryScenesContext& scenes);
core::Result<void> registerDirtCartRoutines(StoryScenesContext& scenes);
core::Result<void> registerScreenShakeRoutine(StoryScenesContext& scenes);
core::Result<void> registerLedgeFallRoutine(StoryScenesContext& scenes);
core::Result<void> registerAngemonPedestalRoutines(StoryScenesContext& scenes);
core::Result<void> registerToyTownRoutines(StoryScenesContext& scenes);
core::Result<void> registerBeetleCupEntryRoutine(StoryScenesContext& scenes);
core::Result<void> registerRemoveMistRoutine(StoryScenesContext& scenes);
core::Result<void> registerBossAndEndingLoadRoutines(StoryScenesContext& scenes);
core::Result<void> registerStartEndingRoutine(StoryScenesContext& scenes);

// The sound bank routine 51 or 52 loads into slot 8; nothing for another routine.
std::optional<std::int32_t> loadRoutineSounds(game::story::RoutineNumber routine);
// The species bank routine 51 also loads (sound_async.c: readVBALLSection(5, 0x73)): the slot and
// the original's species number; nothing for another routine.
struct RoutineSpeciesBank {
  std::int64_t slot = 0;
  std::int32_t type = 0;
  bool operator==(const RoutineSpeciesBank&) const = default;
};
std::optional<RoutineSpeciesBank> loadRoutineSpeciesBank(game::story::RoutineNumber routine);
// Gives slot 8 back to the map once the field is on another map than the one routine 51 or 52
// loaded its bank on (map.c: loadMap).
void dropRoutineSoundsOnNewMap(StoryScenesContext& scenes, GameSession& session);

// What routine 33 writes for an entry on `day` (from 0) with the partner of species number
// `partnerSpecies`: variables 2, 3 and 4.
struct BeetleCupEntry {
  std::int64_t entryDay = 0;
  std::int64_t cup = 0;
  std::int64_t entrant = 0;
};
BeetleCupEntry beetleCupEntry(std::int32_t day, std::int64_t partnerSpecies);
core::Result<void> registerWhiteFadeRoutines(StoryScenesContext& scenes);
core::Result<void> registerMoodBubbleRoutine(StoryScenesContext& scenes);
core::Result<void> registerBirdTransportRoutine(StoryScenesContext& scenes);
core::Result<void> registerBossBuildupRoutine(StoryScenesContext& scenes);
// The card dispenser's engine routine 265 (routine_card_duel.cpp).
core::Result<void> registerCardDuelRoutine(StoryScenesContext& scenes);
// The card packs' engine routine 267 (CardMarketRoutine.cpp).
core::Result<void> registerCardMarketRoutine(StoryScenesContext& scenes);
// The story's card collectors' engine routines 268 and 269 (CardMarketRoutine.cpp).
core::Result<void> registerCollectorRoutines(StoryScenesContext& scenes);
core::Result<void> registerNotebookRoutine(StoryScenesContext& scenes);
// The improved shop job's engine routines 256 to 260 (routine_shop_job.cpp).
core::Result<void> registerShopJobRoutines(StoryScenesContext& scenes);
core::Result<void> registerStoryImprovementRoutine(StoryScenesContext& scenes);
core::Result<void> registerArrivalSectionRoutine(StoryScenesContext& scenes);

} // namespace dwe::session
