#include <ActorSpacing.hpp>
#include <CoreLog.hpp>
#include <Field.hpp>
#include <OverlapWatch.hpp>

#include <algorithm>
#include <format>
#include <utility>
#include <vector>

#include "motion/Bodies.hpp"

namespace dwe::game::field {

namespace {

using scene::Transform;

// How long two characters may stand in each other while the player plays before the watch logs
// it: a player walking through the partner takes about half a second.
constexpr float OverlapGraceSeconds = 1.0F;

} // namespace

void OverlapWatch::watch(const Field& field, float seconds) {
  const std::vector<Body> all = bodiesOf(field);
  std::vector<Pair> now;
  const auto note = [&](scene::Entity a, scene::Entity b, std::string names) {
    const auto old = std::ranges::find_if(
        pairs_, [&](const Pair& watch) { return watch.a == a && watch.b == b; });
    Pair watch = old != pairs_.end() ? *old : Pair{.a = a, .b = b, .names = std::move(names)};
    ++watch.ticks;
    watch.seconds += seconds;
    if (!watch.reported && watch.seconds > OverlapGraceSeconds) {
      watch.reported = true;
      ++episodes_;
      core::logWarning("[positions] overlap {} ticks={} on {}", watch.names, watch.ticks,
                       field.terrain().mapId());
    }
    now.push_back(std::move(watch));
  };
  for (std::size_t i = 0; i < all.size(); ++i) {
    const GroundSquare square = squareOf(field, all[i]);
    // An NPC on a wall cell stands where the original keeps it (separateActors).
    if (all[i].who < FirstNpcWho &&
        inWall(field, field.bodies().world->registry().get<Transform>(all[i].entity).position)) {
      note(all[i].entity, entt::null, std::format("a={} b=wall", nameOf(all[i])));
    }
    for (std::size_t j = i + 1; j < all.size(); ++j) {
      if (bodiesOverlap(square, squareOf(field, all[j]))) {
        note(all[i].entity, all[j].entity,
             std::format("a={} b={}", nameOf(all[i]), nameOf(all[j])));
      }
    }
  }
  for (const Pair& watch : pairs_) {
    const bool goesOn = std::ranges::any_of(
        now, [&](const Pair& kept) { return kept.a == watch.a && kept.b == watch.b; });
    if (!goesOn && watch.reported) {
      core::logDebug("[positions] overlap over {} ticks={}", watch.names, watch.ticks);
    }
  }
  pairs_ = std::move(now);
}

} // namespace dwe::game::field
