#include "care/field/CarePose.hpp"

#include <Field.hpp>

#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"

namespace dwe::app {

namespace {

constexpr double PoseSeconds = 0.7;

} // namespace

void CarePose::start(FieldFeature& scene) {
  seconds_ = PoseSeconds;
  scene.field().stage().holds().holdForItem(game::field::ItemHold::Ground);
  if (pickupClip_) {
    scene.parts().actors.playerSceneClip.playPlayerSceneClip(pickupClip_);
  }
}

bool CarePose::tick(FieldFeature& scene, double seconds) {
  if (seconds_ <= 0.0) {
    return false;
  }
  seconds_ -= seconds;
  if (seconds_ <= 0.0) {
    end(scene);
  }
  return true;
}

void CarePose::end(FieldFeature& scene) {
  seconds_ = 0.0;
  scene.field().stage().holds().holdForItem(game::field::ItemHold::None);
  if (pickupClip_) {
    scene.parts().actors.playerSceneClip.playPlayerSceneClip(std::nullopt);
  }
}

void CarePose::playSound() const {
  if (sound_ != nullptr && pickupSound_) {
    sound_->playSound(pickupSound_->slot, pickupSound_->sound);
  }
}

} // namespace dwe::app
