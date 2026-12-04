#include <dwe/game/battle/hit_particles.hpp>
#include <dwe/game/battle/moves.hpp>
#include <dwe/game/battle/state.hpp>
#include <dwe/game/coop/protocol.hpp>
#include <dwe/net/datagram.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "coop/battle_view/CoopBattleCues.hpp"

namespace coop = dwe::game::coop;
namespace battle = dwe::game::battle;
using dwe::app::CoopCueFollower;
using dwe::app::CoopCueRecorder;
using Sparks = std::array<std::optional<battle::HitParticles::SparkFx>, 4>;

namespace {

battle::BattleState duel(std::int64_t frame) {
  battle::BattleState state;
  state.frame = frame;
  state.fighters.resize(2);
  return state;
}

std::uint16_t tableNumber(battle::MoveRef move) {
  return static_cast<std::uint16_t>(move + 100);
}

coop::BattleFrame frameOf() {
  coop::BattleFrame frame;
  frame.battle = 1;
  frame.frame = 1;
  return frame;
}

std::vector<coop::BattleCue> cuesOf(const CoopCueRecorder& recorder) {
  coop::BattleFrame frame;
  recorder.fill(frame);
  return frame.cues;
}

} // namespace

TEST_CASE("the host's cues start each attack once, from the frame it began on") {
  CoopCueRecorder recorder;
  const Sparks none{};
  battle::BattleState state = duel(40);
  state.fighters[0].attack = battle::ActiveAttack{.move = 5, .target = 1, .frame = 2};
  recorder.observe(state, none, tableNumber);
  std::vector<coop::BattleCue> cues = cuesOf(recorder);
  REQUIRE(cues.size() == 1);
  CHECK(
      cues[0] ==
      coop::BattleCue{
          .tick = 38, .kind = coop::BattleCueKind::Attack, .fighter = 0, .other = 1, .move = 105});
  // The same attack a frame on is no new one; the same move started again is.
  state = duel(41);
  state.fighters[0].attack = battle::ActiveAttack{.move = 5, .target = 1, .frame = 3};
  recorder.observe(state, none, tableNumber);
  CHECK(cuesOf(recorder).size() == 1);
  state = duel(42);
  state.fighters[0].attack = battle::ActiveAttack{.move = 5, .target = 1, .frame = 0};
  recorder.observe(state, none, tableNumber);
  cues = cuesOf(recorder);
  REQUIRE(cues.size() == 2);
  CHECK(cues[1].tick == 42);
  // Older than CueFrames battle frames, they are dropped.
  recorder.observe(duel(42 + coop::CueFrames), none, tableNumber);
  CHECK(cuesOf(recorder).empty());
}

TEST_CASE("the host's cues tell a landed attack and the fighter it struck") {
  CoopCueRecorder recorder;
  const Sparks none{};
  recorder.observe(duel(10), none, tableNumber);
  battle::BattleState state = duel(11);
  battle::AttackInFlight landed;
  landed.attacker = 0;
  landed.defender = 1;
  landed.move = 7;
  state.fighters[1].incoming.push_back(landed);
  recorder.observe(state, none, tableNumber);
  state.frame = 12;
  state.fighters[1].incoming.clear();
  state.fighters[1].pose = battle::Pose::HitReaction;
  state.fighters[1].shown.starts = 4;
  recorder.observe(state, none, tableNumber);
  // Still in the same reaction: no second hit.
  state.frame = 13;
  recorder.observe(state, none, tableNumber);
  const std::vector<coop::BattleCue> cues = cuesOf(recorder);
  REQUIRE(cues.size() == 2);
  CHECK(
      cues[0] ==
      coop::BattleCue{
          .tick = 11, .kind = coop::BattleCueKind::Landed, .fighter = 0, .other = 1, .move = 107});
  CHECK(cues[1] == coop::BattleCue{.tick = 12, .kind = coop::BattleCueKind::Struck, .fighter = 1});
}

TEST_CASE("the host's sparks are each told once, with their lifetime") {
  CoopCueRecorder recorder;
  Sparks sparks{};
  sparks[1] = battle::HitParticles::SparkFx{.spark = battle::HitParticles::Spark::Hit,
                                            .kind = 3,
                                            .position = {10, -20, 30},
                                            .fighter = 1,
                                            .state = 1,
                                            .timer = 12,
                                            .endFrame = 29};
  recorder.observe(duel(5), sparks, tableNumber);
  ++sparks[1]->state;
  --sparks[1]->endFrame;
  recorder.observe(duel(6), sparks, tableNumber);
  coop::BattleFrame frame;
  recorder.fill(frame);
  CHECK(frame.tick == 6);
  REQUIRE(frame.sparks.size() == 1);
  CHECK(frame.sparks[0] ==
        coop::BattleSpark{
            .tick = 5, .spark = 1, .kind = 3, .fighter = 1, .at = {10, -20, 30}, .lifetime = 26});
}

TEST_CASE("the guest plays each battle frame of the host once, with its cues") {
  CoopCueFollower follower;
  coop::BattleFrame frame = frameOf();
  frame.tick = 30;
  frame.cues = {
      {.tick = 29, .kind = coop::BattleCueKind::Attack, .fighter = 0, .other = 1, .move = 4},
      {.tick = 30, .kind = coop::BattleCueKind::Attack, .fighter = 1, .move = 900}};
  std::vector<CoopCueFollower::Step> steps = follower.follow(frame, 10);
  REQUIRE(steps.size() == coop::CueFrames);
  CHECK(steps.back().tick == 30);
  const auto& started = steps[steps.size() - 2].events;
  REQUIRE(started.size() == 1);
  CHECK(started[0].kind == battle::EventKind::AttackStarted);
  CHECK(started[0].fighter == 0);
  CHECK(started[0].other == battle::FighterId{1});
  CHECK(started[0].move == battle::MoveRef{4});
  // A move the guest's catalog lacks starts nothing.
  CHECK(steps.back().events.empty());
  // The same frame again moves nothing; the next ones play only what is new.
  CHECK(follower.follow(frame, 10).empty());
  frame.tick = 32;
  frame.cues.push_back({.tick = 32, .kind = coop::BattleCueKind::Landed, .fighter = 0, .other = 1});
  frame.cues.push_back({.tick = 32, .kind = coop::BattleCueKind::Struck, .fighter = 1});
  frame.sparks = {{.tick = 31, .spark = 1, .kind = 2, .fighter = 1}};
  steps = follower.follow(frame, 10);
  REQUIRE(steps.size() == 2);
  CHECK(steps[0].events.empty());
  CHECK(steps[0].sparks.size() == 1);
  REQUIRE(steps[1].events.size() == 2);
  CHECK(steps[1].events[0].kind == battle::EventKind::AttackLanded);
  CHECK(steps[1].events[0].fighter == 1);
  CHECK(steps[1].events[0].other == battle::FighterId{0});
  CHECK(steps[1].events[1].kind == battle::EventKind::AttackHit);
  CHECK(steps[1].events[1].fighter == 1);
  // A long gap catches up at most MaxSteps frames.
  frame.tick = 500;
  CHECK(follower.follow(frame, 10).size() == CoopCueFollower::MaxSteps);
}

TEST_CASE("a frame with too many cues drops the oldest to fit one datagram") {
  coop::BattleFrame full = frameOf();
  full.fighters.assign(coop::MaxBattleFighters, {.hp = 1, .mp = 1, .maxHp = 1, .maxMp = 1});
  full.figures.assign(coop::MaxBattleFigures, {.slot = 300, .x = -999'999, .z = 999'999});
  full.cues.assign(coop::MaxBattleCues, {.tick = 1});
  full.cues.back().tick = 2;
  full.sparks.assign(coop::MaxBattleSparks, {.tick = 1});
  dwe::app::fitCoopCues(full);
  CHECK(coop::encode(full).size() + 1 <= dwe::net::MaxDatagram);
  REQUIRE_FALSE(full.cues.empty());
  CHECK(full.cues.back().tick == 2);
}

TEST_CASE("the guest swaps a fighter's status visual as the host's frames change its status") {
  using Kind = battle::StatusVisuals::Kind;
  dwe::app::CoopStatusFollower follower;
  coop::BattleFrame frame = frameOf();
  frame.fighters.resize(2);
  CHECK(follower.follow(frame).empty());
  frame.fighters[1].status = static_cast<std::uint8_t>(battle::StatusEffect::Poison);
  std::vector<dwe::app::CoopStatusFollower::Change> changes = follower.follow(frame);
  REQUIRE(changes.size() == 1);
  CHECK(changes[0].fighter == 1);
  CHECK_FALSE(changes[0].hide);
  CHECK(changes[0].show == Kind::Poison);
  CHECK(follower.follow(frame).empty());
  frame.fighters[1].status = static_cast<std::uint8_t>(battle::StatusEffect::Stun);
  changes = follower.follow(frame);
  REQUIRE(changes.size() == 1);
  CHECK(changes[0].hide == Kind::Poison);
  CHECK(changes[0].show == Kind::Stun);
  // Flattened has no visual of its own; a fighter down shows none.
  frame.fighters[1].status = static_cast<std::uint8_t>(battle::StatusEffect::Flatten);
  changes = follower.follow(frame);
  REQUIRE(changes.size() == 1);
  CHECK(changes[0].hide == Kind::Stun);
  CHECK_FALSE(changes[0].show);
  frame.fighters[0].status = static_cast<std::uint8_t>(battle::StatusEffect::Confusion);
  frame.fighters[0].down = true;
  CHECK(follower.follow(frame).empty());
}
