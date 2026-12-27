#include <MapLayerInstances.hpp>

#include <utility>

namespace dwe::render {

void MapLayerInstances::setHidden(std::size_t instance, bool hidden) {
  if (instance < instances_.size()) {
    instances_[instance].hidden = hidden;
  }
}

bool MapLayerInstances::hidden(std::size_t instance) const {
  return instance >= instances_.size() || instances_[instance].hidden;
}

bool MapLayerInstances::shown(std::size_t instance) const {
  if (hidden(instance)) {
    return false;
  }
  const MapLayerInstance& layer = instances_[instance];
  return layer.frame < layer.frames.size() && layer.frames[layer.frame].sprite >= 0;
}

bool MapLayerInstances::shown(const assets::MapTie& tie, const MapSwitches& switches) const {
  const auto isSet = [&switches](std::int32_t trigger) { return switches && switches(trigger); };
  if ((tie.after && !isSet(*tie.after)) || (tie.before && isSet(*tie.before))) {
    return false;
  }
  return (!tie.object || shown(*tie.object)) && (!tie.unless || !shown(*tie.unless));
}

void MapLayerInstances::setStoodIn(std::size_t instance, bool stoodIn) {
  if (instance < instances_.size()) {
    instances_[instance].stoodIn = stoodIn;
  }
}

std::optional<glm::vec2> MapLayerInstances::position(std::size_t instance) const {
  if (instance < instances_.size()) {
    return instances_[instance].position;
  }
  return std::nullopt;
}

void MapLayerInstances::setPosition(std::size_t instance, glm::vec2 position) {
  if (instance < instances_.size()) {
    instances_[instance].position = position;
  }
}

void MapLayerInstances::setOffset(std::size_t instance, glm::vec2 offset) {
  if (instance < instances_.size()) {
    instances_[instance].offset = offset;
  }
}

glm::vec2 MapLayerInstances::offset(std::size_t instance) const {
  return instance < instances_.size() ? instances_[instance].offset : glm::vec2{0.0F};
}

glm::vec2 MapLayerInstances::moved(std::size_t instance) const {
  if (instance >= instances_.size()) {
    return glm::vec2{0.0F};
  }
  const MapLayerInstance& layer = instances_[instance];
  return layer.position + layer.offset - layer.rest;
}

void MapLayerInstances::breakUp(std::size_t instance, std::vector<MapLayerPart> parts) {
  if (instance < instances_.size()) {
    instances_[instance].parts = std::move(parts);
    instances_[instance].frame = 0;
    instances_[instance].timer = 0;
  }
}

void MapLayerInstances::movePart(std::size_t instance, std::int32_t number, glm::vec2 offset,
                                 float turn) {
  if (part(instance, number) != nullptr) {
    MapLayerPart& moved = instances_[instance].parts[static_cast<std::size_t>(number - 1)];
    moved.offset = offset;
    moved.turn = turn;
  }
}

void MapLayerInstances::setLying(std::size_t instance, bool lying) {
  if (instance < instances_.size()) {
    instances_[instance].lying = lying;
  }
}

bool MapLayerInstances::lying(std::size_t instance) const {
  return instance < instances_.size() && instances_[instance].lying;
}

const MapLayerPart* MapLayerInstances::part(std::size_t instance, std::int32_t number) const {
  if (instance >= instances_.size() || number < 1 ||
      std::cmp_greater(number, instances_[instance].parts.size())) {
    return nullptr;
  }
  return &instances_[instance].parts[static_cast<std::size_t>(number - 1)];
}

} // namespace dwe::render
