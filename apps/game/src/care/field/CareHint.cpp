#include "care/field/CareHint.hpp"

#include <FieldFeature.hpp>
#include <FieldParts.hpp>

#include <cmath>
#include <limits>
#include <numbers>
#include <string_view>

namespace dwe::app {

namespace {

constexpr float RingRadius = 170.0F;
constexpr float Nowhere = std::numeric_limits<float>::max();

constexpr std::string_view PileHint = "pile";
constexpr std::string_view BinHint = "bin";

} // namespace

void CareHint::clear() {
  to_.reset();
  view_ = {};
}

std::string_view careHintKind(CareBag bag, bool pileOnMap, bool binOnMap) {
  if (pileOnMap && bag.held < bag.capacity) {
    return PileHint;
  }
  if (binOnMap && bag.held > 0) {
    return BinHint;
  }
  return {};
}

void CareHint::find(const game::field::Field& field, session::PoopAdapter& poop,
                    const CareBins& bins, CareBag bag) {
  clear();
  const glm::vec3 player = field.actors().host().state().position;
  std::optional<glm::vec3> pile;
  float nearest = Nowhere;
  for (const game::partner::PoopPile& onMap : poop.store().onMap(field.terrain().mapId())) {
    const glm::vec3 at = assets::collisionCellCenter({.column = onMap.tile.x, .row = onMap.tile.y});
    if (const float distance = flatDistance(player, at); distance < nearest) {
      nearest = distance;
      pile = at;
    }
  }
  const game::carer::TrashBin* bin = bins.nearest(field.terrain().mapId(), player, Nowhere);
  view_.kind = careHintKind(bag, pile.has_value(), bin != nullptr);
  if (view_.kind == PileHint) {
    to_ = pile;
  } else if (view_.kind == BinHint) {
    to_ = binCentre(*bin);
  }
}

void CareHint::place(FieldFeature& scene) {
  view_.at = glm::vec2{-1.0F};
  if (!to_) {
    return;
  }
  const glm::vec3 player = scene.field().actors().host().state().position;
  const glm::vec2 flat{to_->x - player.x, to_->z - player.z};
  const float length = std::hypot(flat.x, flat.y);
  if (length <= 0.0F) {
    return;
  }
  const glm::vec3 ring{player.x + (flat.x / length * RingRadius), player.y,
                       player.z + (flat.y / length * RingRadius)};
  const auto& camera = scene.parts().view.camera;
  const std::optional<glm::vec2> from = camera.worldToWindow(player);
  const std::optional<glm::vec2> to = camera.worldToWindow(ring);
  const std::optional<glm::vec2> at = camera.worldToWindowFraction(ring);
  if (!from || !to || !at) {
    return;
  }
  view_.at = *at;
  view_.angle = std::atan2(to->y - from->y, to->x - from->x) * 180.0F / std::numbers::pi_v<float>;
}

} // namespace dwe::app
