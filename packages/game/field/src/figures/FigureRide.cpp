#include <CoreLog.hpp>
#include <Field.hpp>
#include <FigurePushes.hpp>
#include <FigureRide.hpp>
#include <Figures.hpp>
#include <ScriptedMotion.hpp>

#include "motion/GuestMotion.hpp"
#include "tick/FieldTick.hpp"

namespace dwe::game::field {

void FigureRide::clear() {
  if (riding()) {
    standUp();
  }
}

void FigureRide::standUp() {
  ridden_.reset();
  marks_.forget();
  entt::registry& registry = field_->bodies().world->registry();
  const scene::Entity player = field_->bodies().player;
  if (!field_->stage().holds().heldByScript()) {
    registry.remove<ScriptedActor>(player);
  } else if (auto* actor = registry.try_get<ScriptedActor>(player)) {
    actor->clip.reset();
  }
}

const FigureOnMap* FigureRide::figure() const {
  return ridden_ ? field_->stage().figures().find(*ridden_) : nullptr;
}

bool FigureRide::mount(std::int32_t figure) {
  const FigureOnMap* there = field_->stage().figures().find(figure);
  if (riding() || there == nullptr || !there->figure.ride || there->sliding() ||
      field_->stage().riders().taken(figure)) {
    return false;
  }
  ridden_ = figure;
  field_->actors().host().dropMoveTarget();
  field_->actors().partner().follow().standHeld();
  const scene::Pose seat = there->seatAt(there->raised());
  entt::registry& registry = field_->bodies().world->registry();
  scene::place(registry.get<scene::Transform>(field_->bodies().player), seat.position, seat.yaw);
  sit();
  core::logDebug("field: the player rides figure '{}'", there->figure.id);
  return true;
}

bool FigureRide::dismount() {
  const FigureOnMap* under = figure();
  if (under == nullptr) {
    return false;
  }
  const glm::vec3 beside = field_->stage().figures().besideFigures(under->position);
  if (beside == under->position) {
    return false;
  }
  const float yaw = under->seatAt(under->raised()).yaw;
  standUp();
  field_->actors().spacing().placePlayerWithPartner({.position = beside, .yaw = yaw});
  return true;
}

void FigureRide::sit() {
  const FigureOnMap* under = figure();
  if (under == nullptr || !under->figure.ride->clip) {
    return;
  }
  entt::registry& registry = field_->bodies().world->registry();
  auto& actor = registry.get_or_emplace<ScriptedActor>(field_->bodies().player);
  if (!actor.clip) {
    actor.clip = under->figure.ride->clip;
  }
}

void FigureRide::carry() {
  const FigureOnMap* under = figure();
  if (under == nullptr) {
    return;
  }
  marks_.clear();
  const scene::Pose seat = under->seatAt(under->raised());
  auto& transform =
      field_->bodies().world->registry().get<scene::Transform>(field_->bodies().player);
  transform.position = seat.position;
  transform.yaw = seat.yaw;
  sit();
}

bool FigureRide::tick(float seconds) {
  if (!riding()) {
    return false;
  }
  FieldCharacters& actors = field_->actors();
  // The day goes on, as while he walks.
  actors.timing().gameTimeRan() = true;
  const std::int32_t frames = actors.host().takeFrames(seconds);
  const FieldInput input = actors.host().input();
  actors.host().input() = {};
  actors.host().walk().motion() = scene::Motion::Idle;
  field_->bodies().world->registry().get<scene::AnimationIntent>(field_->bodies().player) = {};
  tickGuests(*field_, seconds);
  moveGuestPartners(*field_, frames);
  field_->stage().pushes().tick(frames, {});
  tickNpcs(*field_, seconds, false);
  steer(input, seconds);
  return true;
}

void FigureRide::steer(const FieldInput& input, float seconds) {
  const FigureOnMap& under = *figure();
  if (under.sliding()) {
    return;
  }
  if (input.cancelTarget && dismount()) {
    return;
  }
  marks_.find(*field_, under);
  marks_.steer(stickStep(field_->stage().camera(), input, field_->rules().input.deadZone).direction,
               seconds);
  const float reach = static_cast<float>(under.figure.radius) + assets::CollisionCellSize;
  if (input.confirm || (input.moveTarget && marks_.click(*input.moveTarget, reach))) {
    go();
  }
}

void FigureRide::go() {
  const FigureOnMap& under = *figure();
  const RideMark* there = marks_.chosen();
  if (there == nullptr) {
    return;
  }
  const FigurePush push{.figure = under.key, .point = there->point};
  if (!field_->stage().pushes().shutsNobodyIn(push)) {
    core::logDebug("field: figure '{}' stays: a player would be shut in", under.figure.id);
    return;
  }
  field_->stage().pushes().ask(push, under.figure.ride->section);
  marks_.clear();
}

} // namespace dwe::game::field
