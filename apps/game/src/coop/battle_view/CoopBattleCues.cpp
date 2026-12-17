#include "coop/battle_view/CoopBattleCues.hpp"

#include <BattleMoves.hpp>
#include <NetDatagram.hpp>

#include <algorithm>
#include <limits>

namespace dwe::app {

namespace {

namespace coop = game::coop;
using BattleEventKind = game::battle::EventKind;
using game::battle::HitParticles;
using game::battle::Pose;

// HitParticles::spawn keeps a spark's lifetime plus these frames as its end frame.
constexpr std::int32_t SparkEndPadding = 4;

bool sameSpark(const HitParticles::SparkFx& a, const HitParticles::SparkFx& b) {
  return a.spark == b.spark && a.kind == b.kind && a.position == b.position &&
         a.fighter == b.fighter && a.spread == b.spread;
}

std::uint32_t tickOf(std::int64_t frame) {
  return static_cast<std::uint32_t>(
      std::clamp<std::int64_t>(frame, 0, std::numeric_limits<std::uint32_t>::max()));
}

template <typename Cue>
void keepRecent(std::deque<Cue>& cues, std::int64_t tick, std::size_t most) {
  const std::int64_t oldest = tick - static_cast<std::int64_t>(coop::CueFrames) + 1;
  std::erase_if(cues, [oldest](const Cue& cue) { return cue.tick < oldest; });
  while (cues.size() > most) {
    cues.pop_front();
  }
}

void addCueEvent(game::battle::BattleEvents& events, const coop::BattleCue& cue,
                 std::size_t moveCount) {
  switch (cue.kind) {
  case coop::BattleCueKind::Attack:
    if (cue.move < moveCount) {
      events.push_back({.kind = BattleEventKind::AttackStarted,
                        .fighter = cue.fighter,
                        .other = cue.other,
                        .move = cue.move});
    }
    break;
  case coop::BattleCueKind::Landed:
    if (cue.other) {
      events.push_back({.kind = BattleEventKind::AttackLanded,
                        .fighter = *cue.other,
                        .other = cue.fighter,
                        .move = std::nullopt});
    }
    break;
  case coop::BattleCueKind::Struck:
    events.push_back({.kind = BattleEventKind::AttackHit,
                      .fighter = cue.fighter,
                      .other = std::nullopt,
                      .move = std::nullopt});
    break;
  }
}

} // namespace

void CoopCueRecorder::observe(const game::battle::BattleState& state, Sparks sparks,
                              const MoveNumber& moveNumber) {
  if (tick_ && state.frame == *tick_) {
    return;
  }
  if (tick_ && state.frame < *tick_) {
    reset();
  }
  const std::int64_t tick = state.frame;
  tick_ = tick;
  const Look look{.tick = tick,
                  .count = std::min(state.fighters.size(), coop::MaxBattleFighters),
                  .moveNumber = moveNumber};
  std::vector<Seen> now(look.count);
  for (std::size_t id = 0; id < look.count; ++id) {
    const game::battle::Fighter& fighter = state.fighters[id];
    const Seen* before = id < fighters_.size() ? &fighters_[id] : nullptr;
    const auto self = static_cast<std::uint8_t>(id);
    seeAttack(look, fighter, before, now[id], self);
    seeIncoming(look, fighter, before, now[id], self);
    seeStruck(look, fighter, before, now[id], self);
  }
  fighters_ = std::move(now);
  seeSparks(look, sparks);
  keepRecent(cues_, tick, coop::MaxBattleCues);
  keepRecent(sparked_, tick, coop::MaxBattleSparks);
}

void CoopCueRecorder::seeAttack(const Look& look, const game::battle::Fighter& fighter,
                                const Seen* before, Seen& seen, std::uint8_t self) {
  if (!fighter.attack) {
    return;
  }
  seen.attackStart = look.tick - fighter.attack->frame;
  seen.move = fighter.attack->move;
  if (before != nullptr && before->attackStart == seen.attackStart && before->move == seen.move) {
    return;
  }
  std::optional<std::uint8_t> target;
  if (fighter.attack->target && *fighter.attack->target < look.count) {
    target = static_cast<std::uint8_t>(*fighter.attack->target);
  }
  cues_.push_back({.tick = tickOf(*seen.attackStart),
                   .kind = coop::BattleCueKind::Attack,
                   .fighter = self,
                   .other = target,
                   .move = look.moveNumber(seen.move)});
}

void CoopCueRecorder::seeIncoming(const Look& look, const game::battle::Fighter& fighter,
                                  const Seen* before, Seen& seen, std::uint8_t self) {
  std::vector<std::pair<game::battle::FighterId, game::battle::MoveRef>> earlier =
      before != nullptr ? before->incoming : decltype(earlier){};
  for (const game::battle::AttackInFlight& attack : fighter.incoming) {
    const std::pair key{attack.attacker, attack.move};
    seen.incoming.push_back(key);
    if (const auto found = std::ranges::find(earlier, key); found != earlier.end()) {
      earlier.erase(found);
    } else if (attack.attacker < look.count) {
      cues_.push_back({.tick = tickOf(look.tick),
                       .kind = coop::BattleCueKind::Landed,
                       .fighter = static_cast<std::uint8_t>(attack.attacker),
                       .other = self,
                       .move = look.moveNumber(attack.move)});
    }
  }
}

void CoopCueRecorder::seeStruck(const Look& look, const game::battle::Fighter& fighter,
                                const Seen* before, Seen& seen, std::uint8_t self) {
  seen.pose = fighter.pose;
  seen.starts = fighter.shown.starts;
  const bool struck = fighter.pose == Pose::HitReaction || fighter.pose == Pose::Blocking;
  if (struck && (before == nullptr || before->pose != seen.pose || before->starts != seen.starts)) {
    cues_.push_back(
        {.tick = tickOf(look.tick), .kind = coop::BattleCueKind::Struck, .fighter = self});
  }
}

void CoopCueRecorder::seeSparks(const Look& look, Sparks sparks) {
  for (std::size_t slot = 0; slot < sparks.size(); ++slot) {
    const std::optional<HitParticles::SparkFx>& spark = sparks[slot];
    const bool known =
        slot < sparks_.size() && sparks_[slot] && spark && sameSpark(*sparks_[slot], *spark);
    if (!spark || known || spark->fighter >= look.count) {
      continue;
    }
    const std::int32_t lifetime = spark->endFrame + spark->state - SparkEndPadding;
    sparked_.push_back({.tick = tickOf(look.tick),
                        .spark = static_cast<std::uint8_t>(spark->spark),
                        .kind = static_cast<std::uint8_t>(std::clamp(spark->kind, 0, 0xFF)),
                        .fighter = static_cast<std::uint8_t>(spark->fighter),
                        .at = spark->position,
                        .lifetime = static_cast<std::int16_t>(std::clamp(lifetime, 0, 0x7FFF))});
  }
  sparks_.assign(sparks.begin(), sparks.end());
}

void CoopCueRecorder::fill(game::coop::BattleFrame& frame) const {
  frame.tick = tick_ ? tickOf(*tick_) : 0;
  frame.cues.assign(cues_.begin(), cues_.end());
  frame.sparks.assign(sparked_.begin(), sparked_.end());
}

void CoopCueRecorder::reset() {
  tick_.reset();
  fighters_.clear();
  sparks_.clear();
  cues_.clear();
  sparked_.clear();
}

void fitCoopCues(game::coop::BattleFrame& frame) {
  fitCoopCues(frame, [&frame] { return coop::encode(frame).size(); });
}

void fitCoopCues(game::coop::BattleFrame& frame, const std::function<std::size_t()>& encodedSize) {
  while ((!frame.sparks.empty() || !frame.cues.empty()) && encodedSize() + 1 > net::MaxDatagram) {
    if (!frame.sparks.empty()) {
      frame.sparks.erase(frame.sparks.begin());
    } else {
      frame.cues.erase(frame.cues.begin());
    }
  }
}

std::vector<CoopCueFollower::Step> CoopCueFollower::follow(const game::coop::BattleFrame& frame,
                                                           std::size_t moveCount) {
  std::vector<Step> steps;
  if (tick_ && frame.tick < *tick_) {
    tick_.reset();
  }
  if (tick_ && frame.tick == *tick_) {
    return steps;
  }
  std::uint32_t from = tick_ ? *tick_ + 1 : frame.tick - std::min(frame.tick, coop::CueFrames - 1);
  if (frame.tick - from >= MaxSteps) {
    from = frame.tick - MaxSteps + 1;
  }
  tick_ = frame.tick;
  for (std::uint32_t tick = from; tick <= frame.tick; ++tick) {
    Step& step = steps.emplace_back();
    step.tick = tick;
    for (const coop::BattleCue& cue : frame.cues) {
      if (cue.tick == tick) {
        addCueEvent(step.events, cue, moveCount);
      }
    }
    for (const coop::BattleSpark& spark : frame.sparks) {
      if (spark.tick == tick) {
        step.sparks.push_back(spark);
      }
    }
  }
  return steps;
}

std::vector<CoopStatusFollower::Change>
CoopStatusFollower::follow(const game::coop::BattleFrame& frame) {
  using Kind = game::battle::StatusVisuals::Kind;
  const auto kindOf = [](std::uint8_t status) -> std::optional<Kind> {
    switch (static_cast<game::battle::StatusEffect>(status)) {
    case game::battle::StatusEffect::Poison:
      return Kind::Poison;
    case game::battle::StatusEffect::Confusion:
      return Kind::Confusion;
    case game::battle::StatusEffect::Stun:
      return Kind::Stun;
    default:
      return std::nullopt;
    }
  };
  std::vector<Change> changes;
  shown_.resize(frame.fighters.size(), 0);
  for (std::size_t id = 0; id < frame.fighters.size(); ++id) {
    const std::uint8_t status = frame.fighters[id].down ? 0 : frame.fighters[id].status;
    if (status == shown_[id]) {
      continue;
    }
    changes.push_back({.fighter = static_cast<game::battle::FighterId>(id),
                       .hide = kindOf(shown_[id]),
                       .show = kindOf(status)});
    shown_[id] = status;
  }
  return changes;
}

} // namespace dwe::app
