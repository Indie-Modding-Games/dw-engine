#include "GymPorts.hpp"

#include <CoreLog.hpp>
#include <MapCamera.hpp>

#include <cmath>
#include <cstddef>
#include <variant>

#include "GymRewards.hpp"
#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"

namespace dwe::app {
namespace {

using game::gym::Actor;
using game::gym::Award;
using game::gym::CourseRules;
using game::gym::ObjectGroup;
using game::gym::ObjectMove;
using game::gym::Point;
using game::gym::Point3;

std::size_t objectOf(const ObjectGroup& group, std::int32_t index) {
  return static_cast<std::size_t>(group.first) + static_cast<std::size_t>(index);
}

} // namespace

GymPorts::GymPorts(const GymScreenDesc& desc, const game::gym::GymRules& rules,
                   std::vector<GymNotice>& notices)
    : GymFieldPorts({.session = desc.session,
                     .field = &desc.scene->field(),
                     .rules = &rules,
                     .story = desc.story,
                     .inventory = desc.inventory}),
      desc_(&desc), notices_(&notices) {}

bool GymPorts::animationEnded(Actor actor) {
  const std::optional<scene::Entity> entity = session::gymEntityOf(field(), actor);
  return !entity || desc_->scene->parts().actors.actorAnimation.clipPlayedThrough(*entity);
}

void GymPorts::storeObjects(const ObjectGroup& group) {
  stored_.clear();
  render::MapDepthLayers& layers = desc_->scene->parts().view.camera.mapLayers();
  for (std::int32_t index = 0; index < group.count; ++index) {
    stored_.push_back(layers.offset(objectOf(group, index)));
  }
}

void GymPorts::restoreObjects(const ObjectGroup& group) {
  render::MapDepthLayers& layers = desc_->scene->parts().view.camera.mapLayers();
  for (std::size_t index = 0; index < stored_.size(); ++index) {
    layers.setOffset(static_cast<std::size_t>(group.first) + index, stored_.at(index));
  }
  stored_.clear();
}

void GymPorts::moveObjects(const ObjectGroup& group, ObjectMove move) {
  render::MapDepthLayers& layers = desc_->scene->parts().view.camera.mapLayers();
  const glm::vec2 step{static_cast<float>(move.x), static_cast<float>(move.y)};
  for (std::int32_t index = 0; index < group.count; ++index) {
    const std::size_t instance = objectOf(group, index);
    layers.setOffset(instance, layers.offset(instance) + step);
  }
}

void GymPorts::showObjects(const ObjectGroup& group, bool shown) {
  render::MapDepthLayers& layers = desc_->scene->parts().view.camera.mapLayers();
  for (std::int32_t index = 0; index < group.count; ++index) {
    layers.setHidden(objectOf(group, index), !shown);
  }
}

void GymPorts::restartObjects(const ObjectGroup& group) {
  render::MapDepthLayers& layers = desc_->scene->parts().view.camera.mapLayers();
  for (std::int32_t index = 0; index < group.count; ++index) {
    layers.restartAnimation(objectOf(group, index));
  }
}

std::optional<std::int32_t> GymPorts::objectRow(std::int32_t object) {
  const render::MapDepthLayers& layers = desc_->scene->parts().view.camera.mapLayers();
  const auto instance = static_cast<std::size_t>(object);
  const std::optional<glm::vec2> at = layers.position(instance);
  if (!at) {
    return std::nullopt;
  }
  return static_cast<std::int32_t>(std::lround(at->y + layers.offset(instance).y));
}

std::optional<std::int32_t> GymPorts::partnerHeadRow() {
  // overworld.c: getDrawPosition of the partner's location raised by its species' height: the
  // background row the map's objects are placed in.
  game::field::Field& field = desc_->scene->field();
  const render::MapCamera* camera = desc_->scene->parts().view.camera.camera();
  const assets::DigimonRow* row =
      desc_->species != nullptr ? desc_->species->find(partnerSpecies()) : nullptr;
  if (camera == nullptr || row == nullptr) {
    return std::nullopt;
  }
  glm::vec3 head = field.actors().partner().state().position;
  head.y += static_cast<float>(row->height);
  const std::optional<render::BackgroundPoint> point = camera->projectToBackground(head);
  if (!point) {
    return std::nullopt;
  }
  core::logDebug("[port:gym] getDrawPosition(partner head): row {:.1f}", point->pixel.y);
  return static_cast<std::int32_t>(point->pixel.y);
}

void GymPorts::addCloud(Point at) {
  desc_->scene->parts().overlays.fx.fieldEffects().addCloud(at.x, at.z,
                                                            FieldEffectBirth::InObjects);
}

void GymPorts::addParticle(Point3 at) {
  // A point without a height is at the partner's (its location.vy).
  const std::int32_t y =
      at.atPartnerHeight
          ? -static_cast<std::int32_t>(desc_->scene->field().actors().partner().state().position.y)
          : at.y;
  desc_->scene->parts().overlays.fx.fieldEffects().addSpark(0, 0, {at.x, y, at.z}, 0,
                                                            FieldEffectBirth::InObjects);
}

void GymPorts::removeClouds() {
  desc_->scene->parts().overlays.fx.fieldEffects().removeClouds();
}

float GymPorts::clipGroundSpeed(scene::Entity entity, std::uint32_t clip) const {
  return desc_->scene->parts().actors.actorAnimation.clipGroundSpeed(entity, clip);
}

void GymPorts::awarded(const CourseRules& course, const Award& award) {
  if (const auto* brain = std::get_if<game::gym::BrainCourse>(&course.detail)) {
    teachBrains(*desc_, *this, brain->learning, award, *notices_);
  }
}

} // namespace dwe::app
