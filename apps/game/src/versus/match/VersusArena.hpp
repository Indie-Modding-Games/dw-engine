#pragma once

#include <dwe/core/error.hpp>
#include <dwe/game/battle/battle.hpp>
#include <dwe/screens/screen_settings.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>

#include "core/display/GraphicsOptions.hpp"
#include "field/FieldFeature.hpp"
#include "versus/match/VersusArenaDesc.hpp"
#include "versus/match/VersusArenaState.hpp"
#include "versus/match/VersusFlowDesc.hpp"

namespace dwe::app {

// The versus' battles as the original shows them (vs_scene.c: VS_initializeVS, VS_loadVSAssets,
// VS_loadFighterEntities; vs_combat.c: VS__combatMain): the arena on its own stage with the host's
// fighter as the partner (ENTITY_TABLE[1]) and the guest's as the rival (ENTITY_TABLE[2]), each
// moving, turning and animating as the battle has it, the techniques' effects, the statuses and
// hit sparks over them, and the arena's camera following them (the tournament's: the versus
// overlay runs the same camera code). It draws on a field scene of its own, the one the battles of
// the story are drawn on (field/FieldFeature.hpp, battle_scene_view.hpp), and shows the battle the
// flow plays: it decides nothing of it.
//
// Around each battle it shows what the original does, at its 20 frames a second while the flow
// holds the battle (presenting()): the fighters' entrance (vs_intro.c: VS__runIntro, the
// tournament's STD_runIntro), the "BATTLE" banner (vs_combat.c: VS__combatSetup) and, once the
// battle is over, its end (VS__checkEndCondition, VS__deinitializeCombat): the time-up box, the
// winner's "1P WIN" or "2P WIN" letters, the winner's pose and the arena's songs.
//
// It also readies each battle before its first tick as the battles of the story are (the clips of
// its fighters' models, the flights of its techniques), for this machine's flow and for the other
// player's of --versus-loopback: prepare() does only what both machines' content gives.
class VersusArena final : public VersusBattleView {
public:
  static core::Result<std::unique_ptr<VersusArena>> create(VersusArenaDesc desc);
  ~VersusArena() override;

  // The fighters' models and the battle's clips and flights, without showing it.
  void prepare(game::battle::Battle& battle);
  // Loads one more arena's model ahead, hidden, so a series on it does not wait for it; false once
  // every arena's is loaded.
  bool preloadArena();

  void battleStarted(game::battle::Battle& battle) override;
  void battleFrame(const game::battle::Battle& battle,
                   std::span<const game::battle::BattleEvents> ticks) override;
  void battlesOver() override;
  void useArena(std::int32_t arena) override;
  [[nodiscard]] bool presenting() const override;
  void presentFrame(bool confirm) override;
  void showScore(bool shown, bool last, std::optional<std::size_t> winner) override;
  void menuSound(std::int32_t sound) override;
  void addSettings(screens::ScreenSettings& out) const override;

  // Whether the arena shows: then the game draws scene(). Over the score screen only the series'
  // winner's letters show.
  [[nodiscard]] bool showing() const {
    return state_.fight.shown != nullptr &&
           (!state_.show.scoring || state_.show.finalLetters || state_.show.finalDraw);
  }
  // Whether the score screen shows over a black screen (the arena hidden).
  [[nodiscard]] bool scoring() const { return state_.show.scoring; }
  [[nodiscard]] FieldFeature& scene() { return *state_.world.scene; }
  // Once per game tick: the fighters' clips run on.
  void tick(double seconds);
  // Once per drawn frame, before the scene is drawn: alpha between the last two ticks.
  void update(double frameSeconds, float alpha, const GraphicsOptions& graphics);

private:
  VersusArena(VersusArenaDesc desc, std::unique_ptr<ruleset::GameClock> clock,
              std::unique_ptr<FieldFeature> scene);

  VersusArenaState state_;
};

} // namespace dwe::app
