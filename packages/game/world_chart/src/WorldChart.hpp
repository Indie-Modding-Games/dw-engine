#pragma once

#include <CoreMath.hpp>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The world map's data: the zones, the places in them, the roads between places and the pictures
// under it all (apps/docs/modules/game/world_chart.md). Positions are in chart units: the island
// measures 160 x 100 and its top left corner is the origin.
namespace dwe::game::world_chart {

struct Box {
  glm::vec2 min{0.0F};
  glm::vec2 max{0.0F};

  [[nodiscard]] glm::vec2 size() const { return max - min; }
  [[nodiscard]] glm::vec2 centre() const { return (min + max) * 0.5F; }
  [[nodiscard]] bool overlaps(const Box& other) const;
  [[nodiscard]] bool contains(glm::vec2 point) const;
  void include(const Box& other);
};

enum class RoadKind : std::uint8_t {
  Walk,
  // A road whose way changes, and one through old galleries: both on foot.
  Maze,
  Mine,
  Tunnel,
  Boat,
  Bird,
  Lift,
  // One way only, from the first place down to the second.
  Fall,
  // A door from one place into another that stands inside or under it.
  Inside,
};

enum class Service : std::uint8_t {
  Toilet,
  Shop,
  Save,
  Bird,
  Arena,
  Restaurant,
  Cards,
  Training,
  Boat,
  Drinks,
  Fishing,
  Play,
};

// Where a place that has no spot of its own on the ground is from the one it hangs from.
enum class Hanging : std::uint8_t {
  Below,
  Inside,
};

inline constexpr std::size_t ServiceCount = 12;

[[nodiscard]] std::optional<RoadKind> roadKindOf(std::string_view name);
[[nodiscard]] std::string_view nameOf(RoadKind kind);
[[nodiscard]] std::optional<Service> serviceOf(std::string_view name);
[[nodiscard]] std::string_view nameOf(Service service);
[[nodiscard]] std::optional<Hanging> hangingOf(std::string_view name);
[[nodiscard]] std::string_view nameOf(Hanging hanging);

using Outline = std::vector<glm::vec2>;

// Where the outline crosses the height y, from left to right.
[[nodiscard]] std::vector<float> outlineCrossings(const Outline& outline, float y);

struct Zone {
  std::string id;
  // A slot of main.map_names, or the key of a text of the pack that adds the zone.
  std::optional<std::int32_t> nameSlot;
  std::string nameKey;
  // The key of the line that describes it; empty for none.
  std::string about;
  std::string mainPlace;
  // Where its mark goes.
  glm::vec2 at{0.0F};
  std::vector<Outline> outlines;
};

struct Place {
  std::string id;
  std::string zone;
  glm::vec2 at{0.0F};
  std::string nameKey;
  std::vector<Service> services;
  // The place it hangs from (its cellar, the galleries under it) and how; empty for none.
  std::string anchor;
  Hanging hanging = Hanging::Below;
};

struct Road {
  std::string from;
  std::string to;
  RoadKind kind = RoadKind::Walk;
  std::vector<glm::vec2> path;
};

// Where a map of the game sits: the place it belongs to and its own spot.
struct MapSpot {
  std::string place;
  glm::vec2 at{0.0F};
};

// A land of the world level: the island, and those that expansions add.
struct Land {
  std::string id;
  std::string nameKey;
  std::string about;
  glm::vec2 at{0.0F};
  Box box;
  // The way there over the sea; empty for none.
  std::vector<glm::vec2> seaway;
};

// A picture under the roads. The whole of it is `image`; from `detailScale` pixels per unit on, the
// tiles `<image>_<column>_<row>` cover what shows.
struct Picture {
  std::string image;
  Box box;
  std::uint32_t columns = 0;
  std::uint32_t rows = 0;
  float detailScale = 0.0F;
};

struct WorldChart {
  std::vector<Zone> zones;
  std::vector<Place> places;
  std::vector<Road> roads;
  std::vector<Land> lands;
  std::vector<Picture> pictures;
  std::map<std::string, MapSpot, std::less<>> maps;

  [[nodiscard]] const Zone* zone(std::string_view id) const;
  [[nodiscard]] const Place* place(std::string_view id) const;
  [[nodiscard]] const Land* land(std::string_view id) const;
  [[nodiscard]] const MapSpot* spotOf(std::string_view mapId) const;
  [[nodiscard]] const Place* placeOfMap(std::string_view mapId) const;
  // Everything the pictures cover.
  [[nodiscard]] Box bounds() const;
  // The zone whose outline holds the point.
  [[nodiscard]] const Zone* zoneAt(glm::vec2 point) const;
};

// The box around a zone's outlines, or its spot when it has none.
[[nodiscard]] Box boxOf(const Zone& zone);

} // namespace dwe::game::world_chart
