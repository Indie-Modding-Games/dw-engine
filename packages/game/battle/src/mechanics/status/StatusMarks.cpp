#include <StatusMarks.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace dwe::game::battle {

namespace {

using Bubble = StatusMarks::Bubble;
using Stun = StatusMarks::Stun;
using StunRing = StatusMarks::StunRing;
using StunStage = StatusMarks::StunStage;

// BTL_tickPoisonEffect: a bubble on the first frame of every 30; BTL_tickStunEffect: a ring every
// 6 frames, 0x10 frames each, then 8 frames of flashing.
constexpr std::int32_t PoisonCycle = 0x1E;
constexpr std::int32_t StunRingEvery = 6;
constexpr std::int32_t StunRingFrames = 0x10;
constexpr std::int32_t StunFlashFrames = 8;
// rand() % 100 - 50: an offset of up to 50 units either way.
constexpr std::int32_t BubbleSpread = 100;
constexpr std::int32_t BubbleSpreadHalf = 50;
// BTL_tickConfusionEffect: the circle turns 7 and each object spins 0x5B a frame (4096 a turn).
constexpr std::int32_t ConfusionTurn = 7;
constexpr std::int32_t ConfusionSpin = 0x5B;
// The original's rand() gives 15 bits; the battle's own generator is cut to the same.
constexpr std::uint32_t RandMask = 0x7FFF;

std::int32_t rand15(ruleset::Random& random) {
  return static_cast<std::int32_t>(random.next() & RandMask);
}

template <typename Pool>
auto firstFree(Pool& pool) {
  return std::ranges::find_if(pool, [](const auto& slot) { return !slot.has_value(); });
}

// The pool's first free slot takes `value`; its index, or none when the pool is full.
template <typename Pool, typename Value>
std::optional<std::size_t> take(Pool& pool, const Value& value) {
  const auto free = firstFree(pool);
  if (free == pool.end()) {
    return std::nullopt;
  }
  *free = value;
  return static_cast<std::size_t>(free - pool.begin());
}

// BTL_addPoisonBubble: with a free slot, two rolls for its offsets.
void addBubble(std::array<std::optional<Bubble>, status_pools::BubbleSlots>& bubbles,
               ruleset::Random& random, FighterId fighter) {
  const auto free = firstFree(bubbles);
  if (free == bubbles.end()) {
    return;
  }
  const std::int32_t offsetX = (rand15(random) % BubbleSpread) - BubbleSpreadHalf;
  const std::int32_t offsetZ = (rand15(random) % BubbleSpread) - BubbleSpreadHalf;
  *free = Bubble{.fighter = fighter, .frame = 0, .offsetX = offsetX, .offsetZ = offsetZ};
}

// BTL_tickStunEffect: a ring every 6 frames until the sign's frames run out, then 8 frames of
// flashing and 5 of shrinking, and it ends by itself (the fighter keeps its statusFxId).
void tickStun(std::optional<Stun>& sign,
              std::array<std::optional<StunRing>, status_pools::StunRingSlots>& rings) {
  Stun& stun = *sign;
  ++stun.frame;
  switch (stun.stage) {
  case StunStage::Countdown:
    if (stun.frame % StunRingEvery == 0) {
      take(rings, StunRing{.fighter = stun.fighter, .frame = 0});
    }
    if (stun.frame >= stun.duration) {
      stun.stage = StunStage::Flash;
      stun.frame = 1;
    }
    break;
  case StunStage::Flash:
    if (stun.frame >= StunFlashFrames) {
      stun.stage = StunStage::Shrink;
      stun.frame = 1;
    }
    break;
  case StunStage::Shrink:
    if (stun.frame >= StatusMarks::StunShrinkFrames) {
      sign.reset();
    }
    break;
  }
}

// BTL_tickPoisonBubble, BTL_tickStunSubEffect: they end after their frames.
template <typename Pool>
void age(Pool& pool, std::int32_t frames) {
  for (auto& slot : pool) {
    if (slot && ++slot->frame >= frames) {
      slot.reset();
    }
  }
}

} // namespace

void StatusMarks::show(ruleset::Random& random, FighterId fighter, Kind kind,
                       std::int32_t stunFrames) {
  if (shown_.contains(fighter)) {
    return;
  }
  // Each add takes the first free slot of its pool, or none (statusFxId -1) when it is full.
  std::optional<std::size_t> slot;
  switch (kind) {
  case Kind::Poison:
    // battle_effect.c: BTL_addPoisonEffect: the first of the 4 slots, its frame 0.
    slot = take(poisons_, Poison{.fighter = fighter, .frame = 0});
    break;
  case Kind::Confusion:
    if (firstFree(confusions_) != confusions_.end()) {
      Confusion confusion{.fighter = fighter, .angle = 0, .spin = 0, .offsets = {}};
      for (std::int32_t& offset : confusion.offsets) {
        offset = rand15(random);
      }
      slot = take(confusions_, confusion);
    }
    break;
  case Kind::Stun:
    slot = take(stuns_, Stun{.fighter = fighter,
                             .stage = StunStage::Countdown,
                             .frame = 0,
                             .duration = stunFrames});
    break;
  }
  if (slot) {
    shown_[fighter] = *slot;
  }
}

void StatusMarks::hide(FighterId fighter, Kind kind) {
  const auto found = shown_.find(fighter);
  if (found == shown_.end()) {
    return;
  }
  const std::size_t slot = found->second;
  shown_.erase(found);
  // The kind's pool at the fighter's index, if that slot is still the fighter's.
  const auto release = [fighter, slot](auto& pool) {
    if (slot < pool.size() && pool[slot] && pool[slot]->fighter == fighter) {
      pool[slot].reset();
    }
  };
  switch (kind) {
  case Kind::Poison:
    release(poisons_);
    break;
  case Kind::Confusion:
    release(confusions_);
    break;
  case Kind::Stun:
    release(stuns_);
    break;
  }
}

void StatusMarks::tick(ruleset::Random& random) {
  for (std::optional<Poison>& poison : poisons_) {
    if (!poison) {
      continue;
    }
    poison->frame = (poison->frame + 1) % PoisonCycle;
    if (poison->frame == 1) {
      addBubble(bubbles_, random, poison->fighter);
    }
  }
  for (std::optional<Confusion>& confusion : confusions_) {
    if (confusion) {
      confusion->angle += ConfusionTurn;
      confusion->spin += ConfusionSpin;
    }
  }
  for (std::optional<Stun>& stun : stuns_) {
    if (stun) {
      tickStun(stun, stunRings_);
    }
  }
  // The ones just added tick too, as world objects added during the frame's ticks do.
  age(bubbles_, BubbleFrames);
  age(stunRings_, StunRingFrames);
}

void StatusMarks::clear() {
  poisons_.fill(std::nullopt);
  bubbles_.fill(std::nullopt);
  confusions_.fill(std::nullopt);
  stuns_.fill(std::nullopt);
  stunRings_.fill(std::nullopt);
  shown_.clear();
}

std::optional<std::size_t> StatusMarks::shownBy(FighterId fighter) const {
  const auto found = shown_.find(fighter);
  return found != shown_.end() ? std::optional{found->second} : std::nullopt;
}

std::size_t StatusMarks::poisons() const {
  return static_cast<std::size_t>(
      std::ranges::count_if(poisons_, [](const auto& slot) { return slot.has_value(); }));
}

} // namespace dwe::game::battle
