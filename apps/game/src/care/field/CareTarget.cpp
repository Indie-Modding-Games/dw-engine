#include "care/field/CareTarget.hpp"

#include <string_view>

#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"

namespace dwe::app {

namespace {

constexpr float PileReach = 120.0F;
constexpr float BinReach = 170.0F;

constexpr std::string_view ScoopPrompt = "scoop";
constexpr std::string_view ThrowPrompt = "throw";

} // namespace

void CareTarget::clear() {
  pile_.reset();
  bin_ = nullptr;
  prompt_.clear();
}

void CareTarget::find(const game::field::Field& field, session::PoopAdapter& poop,
                      const CareBins& bins, bool scoops, bool throws) {
  const glm::vec3 player = field.actors().host().state().position;
  if (scoops) {
    float nearest = PileReach;
    for (const game::partner::PoopPile& pile : poop.onMap(field.terrain().mapId())) {
      const float distance = flatDistance(
          player, assets::collisionCellCenter({.column = pile.tile.x, .row = pile.tile.y}));
      if (distance <= nearest) {
        nearest = distance;
        pile_ = pile.tile;
      }
    }
  }
  if (!pile_ && throws) {
    bin_ = bins.nearest(field.terrain().mapId(), player, BinReach);
  }
  prompt_ = pile_ ? std::string{ScoopPrompt} : bin_ != nullptr ? std::string{ThrowPrompt} : "";
}

void CareTarget::place(FieldFeature& scene) {
  at_ = glm::vec2{-1.0F};
  if (prompt_.empty() || (!pile_ && bin_ == nullptr)) {
    return;
  }
  glm::vec3 at = pile_ ? assets::collisionCellCenter({.column = pile_->x, .row = pile_->y})
                       : binCentre(*bin_);
  at.y = scene.field().actors().host().state().position.y;
  at_ = scene.parts().view.camera.worldToWindowFraction(at).value_or(at_);
}

} // namespace dwe::app
