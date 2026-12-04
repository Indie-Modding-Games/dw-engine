#pragma once

#include <dwe/game/battle/battle.hpp>
#include <dwe/game/tournament/match_show.hpp>
#include <dwe/screens/screen_settings.hpp>
#include <dwe/session/tournament_adapter.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>

#include "core/display/GraphicsOptions.hpp"
#include "versus/match/VersusArenaFight.hpp"
#include "versus/match/VersusArenaShow.hpp"
#include "versus/match/VersusArenaWorld.hpp"

namespace dwe::app {

// What VersusArena keeps (VersusArena.cpp and the VersusArena*.cpp beside it).
struct VersusArenaState {
  VersusArenaWorld world;
  VersusArenaFight fight;
  VersusArenaShow show;
};

namespace versus_arena {

// btl.c: loadBattleData: the partner's species bank is in slot 4 and the rival's in slot 5
// (vs_scene.c: VS_initializeVS loads the two fighters' banks into slots 4 and 5 the same way).
inline constexpr std::int64_t PartnerSoundSlot = 4;

// VersusArena.cpp: the arena, its fighters' models and its sound.
void setUp(VersusArenaState& s);
// Draws the battle's two species; false, logged, when a model cannot be drawn.
bool showFighters(VersusArenaState& s, const game::battle::BattleState& state);
[[nodiscard]] VersusArenaRig* rigOf(VersusArenaState& s, const game::battle::Battle& battle);
void prepare(VersusArenaState& s, game::battle::Battle& battle);
void battlesOver(VersusArenaState& s);
void useArena(VersusArenaState& s, std::int32_t index);
bool preloadArena(VersusArenaState& s);
[[nodiscard]] const session::TournamentAdapter::ArenaStage& arena(const VersusArenaState& s);
[[nodiscard]] std::string speciesName(const VersusArenaState& s, const std::string& id);
void menuSound(VersusArenaState& s, std::int32_t sound);
void playSong(VersusArenaState& s, std::int32_t track);
void playSound(VersusArenaState& s, std::int32_t sound);
void tick(VersusArenaState& s, double seconds);
void update(VersusArenaState& s, double frameSeconds, float alpha, const GraphicsOptions& graphics);

// VersusArenaFight.cpp: the battle's frames.
void battleStarted(VersusArenaState& s, game::battle::Battle& battle);
void noteMoveStarts(VersusArenaState& s, const game::battle::Battle& battle);
void battleFrame(VersusArenaState& s, const game::battle::Battle& battle,
                 std::span<const game::battle::BattleEvents> ticks);
// The battle ended: the end's steps start (the time-up box or the letters).
void endOnResult(VersusArenaState& s, const game::battle::Battle& battle);
// The fighter the end camera hangs on: the one that lost.
[[nodiscard]] std::size_t loserShown(const VersusArenaState& s);
// Moves the end camera on and takes its view; false while there is none.
bool tickEndCamera(VersusArenaState& s);

// VersusArenaIntro.cpp: the entrance and the banner.
[[nodiscard]] bool presenting(const VersusArenaState& s);
void presentFrame(VersusArenaState& s, bool confirm);
void startIntro(VersusArenaState& s, const game::battle::Battle& battle);
void introFrame(VersusArenaState& s, bool confirm);
void startBanner(VersusArenaState& s);
void bannerFrame(VersusArenaState& s);

// VersusArenaEnd.cpp: the battle's end, the score screen and what the stage shows.
// The battle's fall or its time up: the winner's letters and the end camera, or the drawn
// letters.
void startLetters(VersusArenaState& s, std::optional<std::size_t> winner);
void endFrame(VersusArenaState& s, bool confirm);
void timeUpFrame(VersusArenaState& s, bool confirm);
void startWinnerPose(VersusArenaState& s);
void showScore(VersusArenaState& s, bool shown, bool last, std::optional<std::size_t> winner);
void addSettings(const VersusArenaState& s, screens::ScreenSettings& out);
void showLetters(VersusArenaState& s, const game::tournament::ShowView& view);
void showStage(VersusArenaState& s, const game::tournament::ShowView& view);

} // namespace versus_arena

} // namespace dwe::app
