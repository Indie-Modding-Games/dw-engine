#pragma once

#include <AssetId.hpp>
#include <AssetsAmbience.hpp>
#include <CoreError.hpp>

#include <glm/vec2.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::assets {

class VirtualFileSystem;

// A sound born at a point of the map's picture, or along a line of up to eight.
struct AmbiencePlace {
  std::string sound;
  std::vector<glm::vec2> points;
  // Pixels from full volume to silence.
  float radius = 0.0F;
  float gain = 1.0F;
  // The hours it sounds; none for the sound's own (an animal's), or always.
  std::optional<AmbienceHours> hours;
  // It sounds only while this sprite of the map's objects is shown, or only while it is not.
  std::optional<std::size_t> object;
  std::optional<std::size_t> unless;
};

// The last segment of the id of a map's ambience.
inline constexpr std::string_view AmbienceLeaf = "ambience";

// map/<id>/ambience: what one map has. The top pack's file is the map's, whole.
struct MapAmbience {
  // The map's name in its file, empty when it has none.
  std::string name;
  // The size of the picture its pixels refer to.
  glm::vec2 picture{};
  // None for its region's.
  std::optional<std::string> bed;
  std::vector<AmbiencePlace> places;
  // None for its bed's; empty for silence.
  std::optional<std::vector<std::string>> animals;
  // The map whose shore its waves break on, empty without one.
  std::string shore;
};

core::Result<MapAmbience> parseMapAmbience(std::string_view yaml);

// The asset id of a map's ambience, `map/<id>/ambience`.
core::Result<AssetId> mapAmbienceId(std::string_view mapId);

// Names of a map's file that the catalog lacks, in words.
[[nodiscard]] std::vector<std::string> mapProblems(const AmbienceCatalog& catalog,
                                                   const MapAmbience& map);

// Whether an id is a map's ambience or the catalog, and what is wrong with it in these packs: the
// names, the sound files, the map and the size of its picture. Success for any other id.
core::Result<void> checkAmbience(const VirtualFileSystem& files, const AssetId& id);

} // namespace dwe::assets
