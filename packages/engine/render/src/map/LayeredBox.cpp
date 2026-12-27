#include <map/LayeredBox.hpp>

#include <cmath>

namespace dwe::render {

float numberOf(glm::vec2 position) {
  const float mixed = (position.x * 0.0618F) + (position.y * 0.0327F);
  return mixed - std::floor(mixed);
}

std::optional<LayeredRegion> partOf(const LayeredRegion& region, const LayeredBox& box) {
  const glm::vec2 first = glm::max(region.pixelMin, box.first);
  const glm::vec2 last = glm::min(region.pixelMax, box.last);
  if (first.x >= last.x || first.y >= last.y) {
    return std::nullopt;
  }
  const auto clip = [&region](glm::vec2 pixel) {
    return glm::mix(region.clipMin, region.clipMax,
                    (pixel - region.pixelMin) / (region.pixelMax - region.pixelMin));
  };
  return LayeredRegion{
      .clipMin = clip(first), .clipMax = clip(last), .pixelMin = first, .pixelMax = last};
}

void TiedBoxes::add(const LayeredBox& box, const assets::MapTie& tie) {
  boxes_.push_back(box);
  entries_.push_back({.tie = tie});
}

void TiedBoxes::follow(const MapLayerInstances& objects, const MapSwitches& switches) {
  for (Entry& entry : entries_) {
    entry.shown = objects.shown(entry.tie, switches);
  }
}

void addParts(std::span<const LayeredRegion> regions, std::span<const LayeredBox> boxes,
              std::vector<LayeredRegion>& parts) {
  for (const LayeredBox& box : boxes) {
    for (const LayeredRegion& region : regions) {
      if (const auto part = partOf(region, box)) {
        parts.push_back(*part);
      }
    }
  }
}

} // namespace dwe::render
