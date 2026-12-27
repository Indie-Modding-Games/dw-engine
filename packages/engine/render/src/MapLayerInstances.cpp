#include <MapLayerInstances.hpp>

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

} // namespace dwe::render
