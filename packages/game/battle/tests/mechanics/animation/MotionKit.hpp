#pragma once

// Made-up clips and flights for the motion tests: fighters whose clips move them and time their
// poses, and effects that touch on a fixed attack frame.

#include <Battle.hpp>
#include <BattleFlights.hpp>
#include <BattleMotion.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "../../fixture.hpp"

namespace motion_test {

using namespace battle_test;

inline constexpr std::int32_t Stance = 0x21;
inline constexpr std::int32_t WeakStance = 0x22;
inline constexpr std::int32_t WeakWalk = 0x23;
inline constexpr std::int32_t Walk = 0x24;
inline constexpr std::int32_t Block = 0x25;
inline constexpr std::int32_t Hit = 0x28;
inline constexpr std::int32_t HitFromBehind = 0x29;
inline constexpr std::int32_t Faint = 0x2B;
inline constexpr std::int32_t FirstMove = 0x2E;

// Made-up clips: a walk of 30 units a frame, a hit that steps back `hitStep` a frame for
// `hitFrames` frames, still stances, block and faint, and a move clip of `moveFrames` frames.
struct ClipShape {
  std::size_t hitFrames = 8;
  std::int32_t hitStep = -20;
  std::size_t moveFrames = 20;
};

inline ClipMotion still(std::size_t frames) {
  return {.steps = std::vector<RootStep>(frames), .repeatFrom = std::nullopt};
}

inline FighterClips madeUpClips(const ClipShape& shape = {}) {
  const ClipMotion stance{.steps = {RootStep{}}, .repeatFrom = 0};
  const ClipMotion walk{.steps = {RootStep{.side = 0, .forward = 30}}, .repeatFrom = 0};
  const ClipMotion hit{
      .steps = std::vector<RootStep>(shape.hitFrames, {.side = 0, .forward = shape.hitStep}),
      .repeatFrom = std::nullopt};
  return {{Stance, stance},     {WeakStance, stance}, {WeakWalk, walk},
          {Walk, walk},         {Block, still(9)},    {Hit, hit},
          {HitFromBehind, hit}, {Faint, still(21)},   {FirstMove, still(shape.moveFrames)}};
}

inline BattleSetup clippedDuel(std::vector<std::string> partnerMoves = {"punch"},
                               std::vector<std::string> enemyMoves = {"punch"}) {
  BattleSetup setup = duel(evenStats(400, 120), evenStats(400, 120), partnerMoves, enemyMoves);
  setup.partner.speciesMoves.at(0) = partnerMoves.front();
  setup.enemies.front().speciesMoves.at(0) = enemyMoves.front();
  return setup;
}

inline Battle clippedBattle(BattleSetup setup, std::uint64_t seed, const ClipShape& shape = {}) {
  Battle battle = startBattle(std::move(setup), seed);
  for (FighterId id = 0; id < battle.state().fighters.size(); ++id) {
    battle.setClips(id, madeUpClips(shape));
  }
  return battle;
}

inline double length(Point from, Point to) {
  return std::hypot(static_cast<double>(to.x - from.x), static_cast<double>(to.z - from.z));
}

inline bool happened(const BattleEvents& events, EventKind kind, FighterId fighter) {
  return std::ranges::any_of(events, [&](const BattleEvent& event) {
    return event.kind == kind && event.fighter == fighter;
  });
}

// The frames the first pose `pose` lasts that starts with event `kind` on `fighter`.
inline std::optional<std::int64_t> firstSpan(Battle& battle, EventKind kind, FighterId fighter,
                                             Pose pose) {
  std::optional<std::int64_t> from;
  while (!battle.finished() && battle.state().frame < 4000) {
    const BattleEvents& events = battle.step();
    if (!from && happened(events, kind, fighter)) {
      from = battle.state().frame;
    }
    if (from && battle.state().fighters[fighter].pose != pose) {
      return battle.state().frame - *from;
    }
  }
  return std::nullopt;
}

// A made-up flight: every move touches its defender on the same attack frame, at a fixed point
// or, without one, at the attacker's place.
class FixedFlights final : public AttackFlights {
public:
  explicit FixedFlights(std::int32_t frame, std::optional<Point> at = std::nullopt)
      : frame_(frame), at_(at) {}

  void setBattle(const Battle& battle) { battle_ = &battle; }

  [[nodiscard]] std::optional<EffectLanding>
  landing(std::string_view move, FighterId attacker, FighterId defender,
          std::optional<std::int32_t> clip) const override {
    asked.push_back({std::string{move}, attacker, defender, clip});
    const Point attackerAt =
        battle_ != nullptr ? battle_->state().fighters.at(attacker).position : Point{};
    return EffectLanding{.frame = frame_,
                         .at = at_.has_value() ? at_ : std::optional{attackerAt},
                         .touch = std::nullopt,
                         .facingTarget = {},
                         .laterContacts = {},
                         .committed = std::nullopt};
  }

  struct Question {
    std::string move;
    FighterId attacker = 0;
    FighterId defender = 0;
    std::optional<std::int32_t> clip;
  };
  mutable std::vector<Question> asked;

private:
  std::int32_t frame_;
  std::optional<Point> at_;
  const Battle* battle_ = nullptr;
};

// A made-up flight whose defender moves: the first answer, then another from the next question on.
class ShiftingFlights final : public AttackFlights {
public:
  ShiftingFlights(std::int32_t first, std::int32_t later) : first_(first), later_(later) {}

  [[nodiscard]] std::optional<EffectLanding>
  landing(std::string_view /*move*/, FighterId /*attacker*/, FighterId /*defender*/,
          std::optional<std::int32_t> /*clip*/) const override {
    return EffectLanding{.frame = asked_++ == 0 ? first_ : later_,
                         .at = std::nullopt,
                         .touch = std::nullopt,
                         .facingTarget = {},
                         .laterContacts = {},
                         .committed = std::nullopt};
  }

private:
  std::int32_t first_;
  std::int32_t later_;
  mutable std::int32_t asked_ = 0;
};

// A made-up flight: the partner's shot flies `frames` long and turns it to its target on the first
// `facing` probe frames (face_target); the enemy's moves touch at once.
class FacingFlights final : public AttackFlights {
public:
  FacingFlights(std::int32_t frames, std::int32_t facing) : frames_(frames), facing_(facing) {}

  [[nodiscard]] std::optional<EffectLanding>
  landing(std::string_view /*move*/, FighterId attacker, FighterId /*defender*/,
          std::optional<std::int32_t> /*clip*/) const override {
    if (attacker != PartnerId) {
      return EffectLanding{.frame = 3,
                           .at = std::nullopt,
                           .touch = std::nullopt,
                           .facingTarget = {},
                           .laterContacts = {},
                           .committed = std::nullopt};
    }
    std::vector<std::int32_t> facing(static_cast<std::size_t>(facing_));
    // NOLINTNEXTLINE(modernize-use-ranges): NDK r29's libc++ has no std::ranges::iota.
    std::iota(facing.begin(), facing.end(), 0);
    return EffectLanding{.frame = frames_,
                         .at = std::nullopt,
                         .touch = std::nullopt,
                         .facingTarget = facing,
                         .laterContacts = {},
                         .committed = std::nullopt};
  }

private:
  std::int32_t frames_;
  std::int32_t facing_;
};

inline BattleSetup farShots() {
  BattleSetup setup = clippedDuel({"shot"}, {"shot"});
  setup.enemies.front().position = {.x = 0, .z = 650};
  return setup;
}

} // namespace motion_test
