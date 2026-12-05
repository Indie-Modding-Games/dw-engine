#include <CoreAssert.hpp>
#include <CoreLog.hpp>
#include <StoryOrders.hpp>

#include <algorithm>
#include <optional>
#include <utility>

#include "messages.hpp"

namespace dwe::game::story {

namespace {

// math.c: randomLimit(limit) is (limit * rand()) >> 15.
constexpr int RandomBits = 15;

// current + amount, with current in 0..highest, stopping at 0 and highest; never overflows.
std::int64_t addInRange(std::int64_t current, std::int64_t amount, std::int64_t highest) {
  if (amount >= highest - current) {
    return highest;
  }
  if (amount <= -current) {
    return 0;
  }
  return current + amount;
}

// current - amount, with current in 0..highest, stopping at 0 and highest; never overflows.
std::int64_t subtractInRange(std::int64_t current, std::int64_t amount, std::int64_t highest) {
  if (amount >= current) {
    return 0;
  }
  if (amount <= current - highest) {
    return highest;
  }
  return current - amount;
}

} // namespace

StoryOrders::StoryOrders(StoryStatePort& state, StoryRandomPort& random, StoryRules rules,
                         const StoryRollPort* rolls)
    : variables_{state, rules}, random_{&random}, rolls_{rolls} {}

core::Result<void> StoryOrders::setTrigger(std::int64_t trigger) {
  return variables_.setTrigger(trigger, true);
}

core::Result<void> StoryOrders::unsetTrigger(std::int64_t trigger) {
  return variables_.setTrigger(trigger, false);
}

core::Result<void> StoryOrders::setVariable(std::int64_t variable, std::int64_t value) {
  return variables_.write(variable, variables_.inRange(variable, value));
}

core::Result<void> StoryOrders::addToVariable(std::int64_t variable, std::int64_t amount) {
  // script_interp.c: scriptInstruction28to3F stops a sum past 255 at 255.
  return variables_.read(variable).and_then([&](std::int64_t current) {
    return variables_.write(variable, addInRange(current, amount, variables_.highestOf(variable)));
  });
}

core::Result<void> StoryOrders::reduceVariable(std::int64_t variable, std::int64_t amount) {
  return variables_.read(variable).and_then([&](std::int64_t current) {
    return variables_.write(variable,
                            subtractInRange(current, amount, variables_.highestOf(variable)));
  });
}

core::Result<void> StoryOrders::copyVariable(std::int64_t source, std::int64_t target) {
  return variables_.read(source).and_then([&](std::int64_t value) {
    return variables_.write(target, variables_.inRange(target, value));
  });
}

core::Result<void> StoryOrders::storeRandom(std::int64_t variable, std::int64_t highest) {
  const std::int64_t limit = variables_.inRange(variable, highest) + 1;
  const std::int64_t r = random_->next();
  DWE_ASSERT(r >= 0 && r <= StoryRandomPort::RandomMax);
  if (const std::optional<TunedRoll> tuned =
          rolls_ != nullptr ? rolls_->tuned(variable, highest) : std::nullopt) {
    return variables_.write(variable, tunedRollValue(r, limit, *tuned));
  }
  return variables_.write(variable, (limit * r) >> RandomBits);
}

std::int64_t tunedRollValue(std::int64_t drawn, std::int64_t limit, TunedRoll roll) {
  constexpr std::int64_t Draws = StoryRandomPort::RandomMax + 1;
  const std::int64_t hits = std::clamp<std::int64_t>(roll.hitsAtMost + 1, 1, limit);
  const std::int64_t cut = std::clamp<std::int64_t>(roll.percent, 0, 100) * Draws / 100;
  if (drawn < cut) {
    return drawn * hits / cut;
  }
  if (hits == limit) {
    return limit - 1;
  }
  return hits + ((drawn - cut) * (limit - hits) / (Draws - cut));
}

FrameWait StoryOrders::delay(std::int64_t frames) {
  return FrameWait{.frames = std::max<std::int64_t>(frames, 1), .result = {}};
}

core::Result<MapChangeWait> StoryOrders::warpTo(std::int64_t map, std::int64_t exit,
                                                std::int64_t arrival) {
  if (map < 0 || exit < 0 || !std::in_range<std::int32_t>(map) ||
      !std::in_range<std::int32_t>(exit)) {
    return core::fail(messages::formatMessage(messages::NoSuchPlace, map, exit));
  }
  MapChangeWait change{.map = static_cast<std::int32_t>(map),
                       .exit = static_cast<std::int32_t>(exit),
                       .arrival = std::nullopt};
  if (arrival == NoArrivalSection) {
    core::logDebug("{}", messages::formatMessage(messages::PortWarpTo, map, exit, arrival));
    return change;
  }
  if (!std::in_range<std::uint16_t>(arrival)) {
    return core::fail(messages::formatMessage(messages::NoSuchSection, arrival));
  }
  change.arrival = static_cast<std::uint16_t>(arrival);
  core::logDebug("{}", messages::formatMessage(messages::PortWarpTo, map, exit, arrival));
  return change;
}

core::Result<MapChangeWait> StoryOrders::teleport(std::int64_t variable) const {
  // script_interp.c: scriptInstruction46to58 reads the map and the exit from two variables in a
  // row.
  auto map = variables_.read(variable);
  if (!map) {
    return std::unexpected{map.error()};
  }
  return variables_.read(variable + 1).and_then([&](std::int64_t exit) {
    core::logDebug(
        "{}", messages::formatMessage(messages::PortTeleport, variable, variable + 1, *map, exit));
    return warpTo(*map, exit, NoArrivalSection);
  });
}

} // namespace dwe::game::story
