#include <WorldChart.hpp>

#include <algorithm>
#include <array>
#include <utility>

namespace dwe::game::world_chart {

namespace {

constexpr std::array<std::string_view, 9> RoadNames{"walk", "maze", "mine", "tunnel", "boat",
                                                    "bird", "lift", "fall", "inside"};
constexpr std::array<std::string_view, ServiceCount> ServiceNames{
    "toilet", "shop",     "save", "bird",   "arena",   "restaurant",
    "cards",  "training", "boat", "drinks", "fishing", "play"};
constexpr std::array<std::string_view, 2> HangingNames{"below", "inside"};

template <typename Enum, std::size_t Count>
std::optional<Enum> enumOf(const std::array<std::string_view, Count>& names,
                           std::string_view name) {
  const auto found = std::ranges::find(names, name);
  return found == names.end() ? std::nullopt
                              : std::optional{static_cast<Enum>(found - names.begin())};
}

template <typename Item>
const Item* byId(const std::vector<Item>& items, std::string_view id) {
  const auto found = std::ranges::find(items, id, &Item::id);
  return found == items.end() ? nullptr : &*found;
}

// A ray to the right of a point inside crosses the outline an odd number of times.
bool insideOutline(const Outline& outline, glm::vec2 point) {
  const auto right = std::ranges::count_if(outlineCrossings(outline, point.y),
                                           [&](float x) { return x > point.x; });
  return right % 2 != 0;
}

} // namespace

std::vector<float> outlineCrossings(const Outline& outline, float y) {
  std::vector<float> xs;
  for (std::size_t i = 0, before = outline.size() - 1; i < outline.size(); before = i++) {
    const glm::vec2 a = outline[i];
    const glm::vec2 b = outline[before];
    if ((a.y > y) != (b.y > y)) {
      xs.push_back(((b.x - a.x) * (y - a.y) / (b.y - a.y)) + a.x);
    }
  }
  std::ranges::sort(xs);
  return xs;
}

std::optional<RoadKind> roadKindOf(std::string_view name) {
  return enumOf<RoadKind>(RoadNames, name);
}

std::string_view nameOf(RoadKind kind) {
  return RoadNames.at(std::to_underlying(kind));
}

std::optional<Service> serviceOf(std::string_view name) {
  return enumOf<Service>(ServiceNames, name);
}

std::string_view nameOf(Service service) {
  return ServiceNames.at(std::to_underlying(service));
}

std::optional<Hanging> hangingOf(std::string_view name) {
  return enumOf<Hanging>(HangingNames, name);
}

std::string_view nameOf(Hanging hanging) {
  return HangingNames.at(std::to_underlying(hanging));
}

bool Box::overlaps(const Box& other) const {
  return min.x < other.max.x && other.min.x < max.x && min.y < other.max.y && other.min.y < max.y;
}

bool Box::contains(glm::vec2 point) const {
  return point.x >= min.x && point.x <= max.x && point.y >= min.y && point.y <= max.y;
}

void Box::include(const Box& other) {
  min = glm::min(min, other.min);
  max = glm::max(max, other.max);
}

const Zone* WorldChart::zone(std::string_view id) const {
  return byId(zones, id);
}

const Place* WorldChart::place(std::string_view id) const {
  return byId(places, id);
}

const Land* WorldChart::land(std::string_view id) const {
  return byId(lands, id);
}

const MapSpot* WorldChart::spotOf(std::string_view mapId) const {
  const auto found = maps.find(mapId);
  return found == maps.end() ? nullptr : &found->second;
}

const Place* WorldChart::placeOfMap(std::string_view mapId) const {
  const MapSpot* spot = spotOf(mapId);
  return spot == nullptr ? nullptr : place(spot->place);
}

Box WorldChart::bounds() const {
  if (pictures.empty()) {
    return {};
  }
  Box box = pictures.front().box;
  for (const Picture& picture : pictures) {
    box.include(picture.box);
  }
  return box;
}

Box boxOf(const Zone& zone) {
  const glm::vec2 seed = zone.outlines.empty() ? zone.at : zone.outlines.front().front();
  Box box{.min = seed, .max = seed};
  for (const Outline& outline : zone.outlines) {
    for (const glm::vec2 point : outline) {
      box.include({.min = point, .max = point});
    }
  }
  return box;
}

const Zone* WorldChart::zoneAt(glm::vec2 point) const {
  const auto holds = [point](const Zone& zone) {
    return std::ranges::any_of(
        zone.outlines, [point](const Outline& outline) { return insideOutline(outline, point); });
  };
  const auto found = std::ranges::find_if(zones, holds);
  return found == zones.end() ? nullptr : &*found;
}

} // namespace dwe::game::world_chart
