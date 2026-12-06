#pragma once

#include <BattleEvents.hpp>
#include <BattleState.hpp>
#include <CoopProtocol.hpp>
#include <HitParticles.hpp>
#include <StatusVisuals.hpp>

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace dwe::app {

// The host: what its battle's frames started that the guests' views play themselves
// (apps/docs/architecture/coop-combat.md §7.2), read from the battle as often as the game ticks.
class CoopCueRecorder {
public:
  using Sparks = std::span<const std::optional<game::battle::HitParticles::SparkFx>>;
  // A move's number in the move table, the same on every game of the session.
  using MoveNumber = std::function<std::uint16_t(game::battle::MoveRef)>;

  void observe(const game::battle::BattleState& state, Sparks sparks, const MoveNumber& moveNumber);
  // The battle frame and the cues and sparks of the last CueFrames of them.
  void fill(game::coop::BattleFrame& frame) const;
  void reset();

private:
  struct Seen {
    std::optional<std::int64_t> attackStart;
    game::battle::MoveRef move = 0;
    std::vector<std::pair<game::battle::FighterId, game::battle::MoveRef>> incoming;
    game::battle::Pose pose = game::battle::Pose::Standing;
    std::uint32_t starts = 0;
  };
  struct Look {
    std::int64_t tick = 0;
    std::size_t count = 0;
    const MoveNumber& moveNumber;
  };

  void seeAttack(const Look& look, const game::battle::Fighter& fighter, const Seen* before,
                 Seen& seen, std::uint8_t self);
  void seeIncoming(const Look& look, const game::battle::Fighter& fighter, const Seen* before,
                   Seen& seen, std::uint8_t self);
  void seeStruck(const Look& look, const game::battle::Fighter& fighter, const Seen* before,
                 Seen& seen, std::uint8_t self);
  void seeSparks(const Look& look, Sparks sparks);

  std::optional<std::int64_t> tick_;
  std::vector<Seen> fighters_;
  std::vector<std::optional<game::battle::HitParticles::SparkFx>> sparks_;
  std::deque<game::coop::BattleCue> cues_;
  std::deque<game::coop::BattleSpark> sparked_;
};

// Drops the oldest sparks, then the oldest cues, until the frame fits one datagram.
void fitCoopCues(game::coop::BattleFrame& frame);
// The same for a frame sent inside another message: encodedSize is that message's encoded size.
void fitCoopCues(game::coop::BattleFrame& frame, const std::function<std::size_t()>& encodedSize);

// The guest: the battle frames each frame of the host moves its view on by, and the effects'
// events and the sparks of each one. Attacks name moves of the guest's catalog (`moveCount`).
class CoopCueFollower {
public:
  static constexpr std::uint32_t MaxSteps = 20;

  struct Step {
    std::uint32_t tick = 0;
    game::battle::BattleEvents events;
    std::vector<game::coop::BattleSpark> sparks;
  };

  [[nodiscard]] std::vector<Step> follow(const game::coop::BattleFrame& frame,
                                         std::size_t moveCount);
  void reset() { tick_.reset(); }

private:
  std::optional<std::uint32_t> tick_;
};

// The guest: the status visuals to swap as the fighters' statuses in the host's frames change.
class CoopStatusFollower {
public:
  struct Change {
    game::battle::FighterId fighter = 0;
    std::optional<game::battle::StatusVisuals::Kind> hide;
    std::optional<game::battle::StatusVisuals::Kind> show;
  };

  [[nodiscard]] std::vector<Change> follow(const game::coop::BattleFrame& frame);
  void reset() { shown_.clear(); }

private:
  std::vector<std::uint8_t> shown_;
};

} // namespace dwe::app
