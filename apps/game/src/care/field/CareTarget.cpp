#include "care/field/CareTarget.hpp"

#include <FieldFeature.hpp>
#include <FieldParts.hpp>

#include <glm/common.hpp>

#include <numeric>
#include <string_view>
#include <vector>

#include "care/field/BinReach.hpp"

namespace dwe::app {

namespace {

constexpr std::string_view ScoopPrompt = "scoop";
constexpr std::string_view ThrowPrompt = "throw";

} // namespace

glm::vec2 overPoints(std::span<const glm::vec2> points) {
  glm::vec2 low = points.front();
  glm::vec2 high = low;
  for (const glm::vec2 point : points) {
    low = glm::min(low, point);
    high = glm::max(high, point);
  }
  return {std::midpoint(low.x, high.x), low.y};
}

void CareTarget::clear() {
  pile_.reset();
  bin_ = nullptr;
  prompt_.clear();
  model_.clear();
  hint_.clear();
}

void CareTarget::find(const game::field::Field& field, session::PoopAdapter& poop,
                      const CareBins& bins, CareHands hands, CareReach reach) {
  const glm::vec3 player = field.actors().host().state().position;
  const game::carer::TrashBin* bin = hands.bag.held > 0
                                         ? bins.nearest(field.terrain().mapId(), player,
                                                        contactReach(field.rules()) + reach.pastBin)
                                         : nullptr;
  const bool full = hands.bag.held >= hands.bag.capacity;
  if (hands.scoops && (!full || bin == nullptr)) {
    float nearest = reach.pile;
    for (const game::partner::PoopPile& pile : poop.store().onMap(field.terrain().mapId())) {
      const float distance = flatDistance(
          player, assets::collisionCellCenter({.column = pile.tile.x, .row = pile.tile.y}));
      if (distance <= nearest) {
        nearest = distance;
        pile_ = pile.tile;
      }
    }
  }
  bin_ = pile_ ? nullptr : bin;
  model_.clear();
  if (pile_ && poop.rules()) {
    model_ = poop.rules()->look.model.str();
  } else if (bin_ != nullptr) {
    model_ = bin_->model;
  }
  prompt_ = pile_ ? std::string{ScoopPrompt} : bin_ != nullptr ? std::string{ThrowPrompt} : "";
}

bool CareTarget::takesConfirm(game::field::TalkReach::Interaction onField) const {
  return pile_.has_value() ||
         (bin_ != nullptr && onField == game::field::TalkReach::Interaction::None);
}

void CareTarget::place(FieldFeature& scene) {
  hint_.place(scene);
  at_ = glm::vec2{-1.0F};
  if (prompt_.empty() || (!pile_ && bin_ == nullptr)) {
    return;
  }
  glm::vec3 at =
      pile_ ? assets::collisionCellCenter({.column = pile_->x, .row = pile_->y}) : binCentre(*bin_);
  at.y = scene.field().actors().host().state().position.y;
  const FieldCamera& camera = scene.parts().view.camera;
  at_ = camera.worldToWindowFraction(at).value_or(at_);
  const auto top = scene.parts().maps.props.topOf(model_, at);
  if (!top) {
    return;
  }
  std::vector<glm::vec2> points;
  for (const glm::vec3 corner : *top) {
    if (const std::optional<glm::vec2> point = camera.worldToWindowFraction(corner)) {
      points.push_back(*point);
    }
  }
  if (!points.empty()) {
    at_ = overPoints(points);
  }
}

} // namespace dwe::app
