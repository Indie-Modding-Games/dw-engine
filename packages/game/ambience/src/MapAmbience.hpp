#pragma once

#include <AmbienceMoment.hpp>
#include <AmbienceTypes.hpp>
#include <VirtualFileSystem.hpp>

#include <glm/vec2.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::ambience {

struct HeardPlace {
  AmbienceSound sound;
  std::vector<glm::vec2> points;
  float radius = 0.0F;
  float gain = 1.0F;
  AmbienceHours hours = EveryHour;
  // The sprite of the map it sounds with, or without.
  std::optional<std::size_t> object;
  std::optional<std::size_t> unless;
};

[[nodiscard]] inline bool followsSprite(const HeardPlace& place) {
  return place.object.has_value() || place.unless.has_value();
}
// Whether the map's sprites let a place sound.
[[nodiscard]] bool openNow(const HeardPlace& place, const AmbienceMoment& moment);

// A map's ambience with its names resolved: its bed's loops, the places that loop, the places an
// animal calls from and the animals heard anywhere.
struct FieldAmbience {
  glm::vec2 picture{};
  std::optional<AmbienceBed> bed;
  std::vector<HeardPlace> loops;
  std::vector<HeardPlace> callers;
  std::vector<std::string> animals;
};

// The first region with a pattern that matches a map, or nullptr.
[[nodiscard]] const AmbienceRegion* regionOf(const AmbienceCatalog& catalog,
                                             std::string_view mapId);

// What a map sounds like: its own file over its region's defaults; names the catalog lacks are left
// out. Silence without either.
[[nodiscard]] FieldAmbience fieldAmbience(const AmbienceCatalog& catalog, const MapAmbience* map,
                                          std::string_view mapId);

// The map's file and its region's defaults from the packs. A bad file is a warning and counts as
// none.
[[nodiscard]] FieldAmbience loadFieldAmbience(const AmbienceCatalog& catalog,
                                              const assets::VirtualFileSystem& files,
                                              std::string_view mapId);

} // namespace dwe::game::ambience
