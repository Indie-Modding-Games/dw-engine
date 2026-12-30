#include "mechanics/effects/EffectOrigins.hpp"

#include <SpeciesEffects.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <optional>
#include <span>
#include <string_view>

namespace dwe::game::battle {

namespace {

using assets::EffectBoneOffset;
using assets::EffectPoint;

using OriginEntries = std::span<const EffectBoneOffset>;

// The chest's height over the ground, in tenths of the species' height.
constexpr std::int32_t ChestTenths = 6;
constexpr std::int32_t Tenths = 10;

const EffectBoneOffset* entryOf(OriginEntries entries, std::string_view species) {
  const auto found = std::ranges::find(entries, species, &EffectBoneOffset::species);
  return found != entries.end() ? &*found : nullptr;
}

EffectBoneOffset originAt(const EffectBody& body, const EffectPoint& point) {
  return {.species = body.species, .bone = point.bone, .offset = point.offset};
}

// A point on a joint moves as `origins` says; one it does not name stays, when the model has the
// joint.
std::optional<EffectBoneOffset> borrowedOrigin(OriginEntries entries, const EffectBody& body) {
  const EffectBoneOffset* entry = entryOf(entries, body.effects->like);
  if (entry == nullptr || entry->bone == 0) {
    return entry != nullptr ? std::optional{*entry} : std::nullopt;
  }
  const auto& moves = body.effects->origins;
  const auto move = std::ranges::find_if(moves, [&](const assets::EffectPointMove& each) {
    return each.bone == entry->bone && (!each.offset || *each.offset == entry->offset);
  });
  if (move != moves.end()) {
    return originAt(body, move->to);
  }
  return entry->bone < body.joints ? std::optional{*entry} : std::nullopt;
}

std::optional<EffectBoneOffset> closestPlace(OriginEntries entries, const EffectBody& body,
                                             const EffectFighters& fighters) {
  const auto places = std::ranges::count(entries, std::int16_t{0}, &EffectBoneOffset::bone);
  if (body.effects->always || places * 2 < std::ssize(entries)) {
    return std::nullopt;
  }
  std::optional<EffectBoneOffset> closest;
  std::int32_t least = std::numeric_limits<std::int32_t>::max();
  for (const EffectBoneOffset& entry : entries) {
    const std::optional<std::int32_t> radius =
        entry.bone == 0 ? fighters.radiusOf(entry.species) : std::nullopt;
    if (radius && std::abs(*radius - body.radius) < least) {
      least = std::abs(*radius - body.radius);
      closest = entry;
    }
  }
  return closest;
}

EffectBoneOffset ownOrigin(const EffectBody& body) {
  const EffectPoint chest{.bone = 0,
                          .offset = {0,
                                     static_cast<std::int16_t>(-body.height * ChestTenths / Tenths),
                                     static_cast<std::int16_t>(-body.radius)}};
  return originAt(body, body.effects->origin.value_or(chest));
}

} // namespace

std::optional<EffectBoneOffset> effectOriginOf(OriginEntries entries, const EffectBody& body,
                                               const EffectFighters& fighters) {
  if (const EffectBoneOffset* own = entryOf(entries, body.species)) {
    return *own;
  }
  if (body.effects == nullptr) {
    return std::nullopt;
  }
  if (const auto borrowed = borrowedOrigin(entries, body)) {
    return borrowed;
  }
  if (const auto place = closestPlace(entries, body, fighters)) {
    return place;
  }
  return ownOrigin(body);
}

} // namespace dwe::game::battle
