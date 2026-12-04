#include "field/FieldFeature.hpp"

#include <memory>
#include <span>
#include <utility>

#include "field/scene/FieldParts.hpp"
#include "field/scene/FieldScene.hpp"

namespace dwe::app {

core::Result<std::unique_ptr<FieldFeature>>
FieldFeature::create(render::Renderer& renderer, const assets::VirtualFileSystem& files,
                     const FieldSceneDesc& desc) {
  auto scene = FieldScene::create(renderer, files, desc);
  if (!scene) {
    return std::unexpected{scene.error()};
  }
  return std::unique_ptr<FieldFeature>(new FieldFeature(std::move(*scene)));
}

FieldFeature::FieldFeature(std::unique_ptr<FieldScene> scene) : scene_(std::move(scene)) {}

FieldFeature::~FieldFeature() = default;

void FieldFeature::tick(const game::field::FieldInput& input, float seconds) {
  scene_->tick(input, {}, seconds);
}

void FieldFeature::tick(const game::field::FieldInput& input,
                        std::span<const GuestFieldIntent> guests, float seconds) {
  scene_->tick(input, guests, seconds);
}

void FieldFeature::finishTick() {
  scene_->finishTick();
}

void FieldFeature::update(double frameSeconds, float alpha, features::field::FieldClock clock) {
  scene_->update(frameSeconds, alpha, clock);
}

void FieldFeature::setStage(const FieldStage& stage) {
  scene_->setStage(stage);
}

game::field::Field& FieldFeature::field() {
  return *scene_->core().field;
}

const game::field::Field& FieldFeature::field() const {
  return *scene_->core().field;
}

FieldParts& FieldFeature::parts() {
  return scene_->parts();
}

const FieldParts& FieldFeature::parts() const {
  return scene_->parts();
}

const features::field::FieldQueries& FieldFeature::queries() const {
  return scene_->parts().queries;
}

features::field::FieldActorsPort& FieldFeature::actorsPort() {
  return scene_->parts().actorsPort;
}

features::field::FieldWarpsPort& FieldFeature::warps() {
  return scene_->parts().warps;
}

} // namespace dwe::app
