#pragma once

#include <dwe/game/battle/status_visuals.hpp>
#include <dwe/game/coop/protocol.hpp>

#include <glm/vec2.hpp>

#include <cstdint>
#include <optional>
#include <vector>

#include "coop/battle_view/CoopBattleCues.hpp"
#include "coop/battle_view/CoopBattleEffects.hpp"
#include "coop/battle_view/CoopBattleView.hpp"
#include "coop/battles/FollowedBattle.hpp"
#include "field/FieldFeature.hpp"
#include "field/battle/BattleTypes.hpp"

namespace dwe::app {

class PlaySession;

// The battle a guest follows on its own field: the fighters held where the frames put them, the
// throws, the status glows, the moves' effects and sounds, and the camera on the fight.
class GuestBattleScene {
public:
  explicit GuestBattleScene(FollowedBattle& followed) : followed_{&followed} {}

  // A watched battle began.
  void start(PlaySession& play, const game::coop::BattleBegin& begin);
  // Each tick while it is watched: true when a new frame was shown.
  bool show(PlaySession& play, bool duel);
  // The throws, glows, effects and sounds stop; lookBack gives the camera back.
  void stop(PlaySession& play);
  void lookBack(PlaySession& play);
  void forgetFrame() { shown_.frame.reset(); }
  void reset();

private:
  void followThrows(PlaySession& play, const game::coop::BattleFrame& frame, std::uint32_t frames);
  void showFlyingItem(PlaySession& play, const CoopThrowFollower::Step& step);
  void showStatuses(const game::coop::BattleFrame& frame);
  void stepThrowClips(PlaySession& play);
  void lookAtBattle(PlaySession& play, const game::coop::BattleFrame& frame, std::uint32_t frames);
  [[nodiscard]] game::coop::PlayerId self() const { return followed_->mirror.self(); }

  // What the scene shows of the battle: its last frame, sounds, throws, glows and effects, and the
  // background pixel this guest's camera shows while it follows the fight.
  struct Shown {
    std::optional<std::uint32_t> frame;
    CoopBattleSounds sounds;
    CoopThrowFollower throws;
    std::vector<game::coop::PlayerId> throwing;
    CoopBattleEffects effects;
    std::optional<game::battle::StatusVisuals> glows;
    std::vector<StatusBody> glowBodies;
    CoopStatusFollower statuses;
    std::optional<glm::vec2> fightCamera;
  };

  FollowedBattle* followed_;
  Shown shown_;
};

} // namespace dwe::app
