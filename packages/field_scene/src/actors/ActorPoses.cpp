#include "actors/ActorPoses.hpp"

#include <FieldActor.hpp>
#include <ModelData.hpp>
#include <SceneComponents.hpp>
#include <SceneWorld.hpp>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "actors/FieldCast.hpp"
#include "light/GroundTint.hpp"
#include "scene/FieldCore.hpp"

namespace dwe::app {

namespace {

// The node's joint in model space (a skin matrix is the joint's model-space transform times its
// inverse bind matrix), or nothing when the skin does not move it.
// Where the drawn bone is, so that an effect follows the chibi style's.
std::optional<glm::mat4> jointSpaceOf(const ActorPoses& poses, const FieldActor& actor,
                                      std::uint32_t node) {
  if (!actor.model->skin) {
    return std::nullopt;
  }
  const assets::ModelSkin& skin = *actor.model->skin;
  const std::span<const glm::mat4> joints = poses.drawnJoints(actor);
  const auto found = std::ranges::find(skin.joints, node);
  const auto joint = static_cast<std::size_t>(found - skin.joints.begin());
  if (found == skin.joints.end() || joint >= joints.size() ||
      joint >= skin.inverseBindMatrices.size()) {
    return std::nullopt;
  }
  return joints[joint] * glm::inverse(skin.inverseBindMatrices[joint]);
}

} // namespace

void ActorPoses::playerFacePartner() {
  core_.field->actors().playerFacePartner();
}

std::optional<glm::vec3> ActorPoses::playerNodePoint(std::uint32_t node, glm::vec3 offset) const {
  return nodePoint(*cast_.playerActor, node, offset);
}

std::optional<glm::mat4> ActorPoses::playerNodeTransform(std::uint32_t node) const {
  const FieldActor& actor = *cast_.playerActor;
  const std::optional<glm::mat4> jointSpace = jointSpaceOf(*this, actor, node);
  if (!jointSpace) {
    return std::nullopt;
  }
  const auto& transform = core_.world.registry().get<scene::Transform>(actor.entity);
  return glm::rotate(glm::translate(glm::mat4{1.0F}, transform.position), transform.yaw,
                     glm::vec3{0.0F, 1.0F, 0.0F}) *
         *jointSpace;
}

std::optional<glm::vec3> ActorPoses::entityNodePoint(scene::Entity entity, std::uint32_t node,
                                                     glm::vec3 offset) const {
  if (cast_.playerActor->entity == entity) {
    return nodePoint(*cast_.playerActor, node, offset);
  }
  if (cast_.partnerActor->entity == entity) {
    return nodePoint(*cast_.partnerActor, node, offset);
  }
  const auto found = std::ranges::find(cast_.npcActors, entity, &FieldActor::entity);
  if (found == cast_.npcActors.end()) {
    return std::nullopt;
  }
  return nodePoint(**found, node, offset);
}

void ActorPoses::setPlayerYaw(float yaw) {
  setEntityYaw(cast_.playerActor->entity, yaw);
}

void ActorPoses::setEntityYaw(scene::Entity entity, float yaw) {
  auto* transform = core_.world.registry().try_get<scene::Transform>(entity);
  if (transform != nullptr) {
    transform->yaw = yaw;
    transform->previousYaw = yaw;
  }
}

std::span<const glm::mat4> ActorPoses::drawnJoints(const FieldActor& actor) const {
  // While update draws a held fighter with smooth motion, its clip between the ticks
  // (battle_glide.hpp: ClipTween); the battle's logic reads the tick's pose. A scene's clip over
  // the fighter (the victory pose) moves the player alone, so the player draws it.
  const bool smooth = core_.frame.drawAhead && core_.field->actors().timing().smoothMotion();
  if (smooth && actor.clipFade.draws(*actor.player)) {
    const animation::SkinPose& body = actor.clipFade.body();
    return drawsChibi(state_.chibiMode, actor.originalModel, actor.chibiOptOut)
               ? state_.chibiJoints.of(*actor.model, actor.chibi, body.nodes(), body.joints())
               : body.joints();
  }
  if (smooth && actor.fighter && actor.clipTween.follows(*actor.player)) {
    return drawsChibi(state_.chibiMode, actor.originalModel, actor.chibiOptOut)
               ? state_.chibiJoints.of(*actor.model, actor.chibi, actor.clipTween.nodes(),
                                       actor.clipTween.joints())
               : actor.clipTween.joints();
  }
  // The chibi style reshapes the drawing only (chibi_style.hpp).
  return drawsChibi(state_.chibiMode, actor.originalModel, actor.chibiOptOut)
             ? state_.chibiJoints.of(*actor.model, actor.chibi, *actor.player)
             : actor.player->jointMatrices();
}

scene::Pose ActorPoses::heldPlace(const FieldActor& actor) const {
  if (core_.frame.drawAhead && actor.fighter && actor.fighterGlide.started() &&
      core_.field->actors().timing().smoothMotion()) {
    return actor.fighterGlide.drawn(*core_.frame.drawAhead);
  }
  const auto& transform = core_.world.registry().get<scene::Transform>(actor.entity);
  return {.position = transform.position, .yaw = transform.yaw};
}

scene::Pose ActorPoses::drawnPose(scene::Entity entity, float alpha) const {
  if (core_.frame.drawAhead && core_.field->actors().timing().smoothMotion()) {
    const auto held = [entity](const FieldActor& actor) {
      return actor.entity == entity && actor.fighter && actor.fighterGlide.started();
    };
    if (held(*cast_.partnerActor)) {
      return heldPlace(*cast_.partnerActor);
    }
    for (const auto& [id, body] : cast_.coopBodies) {
      if (body.partner.actor && held(*body.partner.actor)) {
        return heldPlace(*body.partner.actor);
      }
    }
    for (const auto& actor : cast_.npcActors) {
      if (held(*actor)) {
        return heldPlace(*actor);
      }
    }
    for (const auto& staged : cast_.stageFighters) {
      if (held(*staged.second)) {
        return heldPlace(*staged.second);
      }
    }
  }
  return core_.field->actors().timing().drawnPose(entity, alpha);
}

std::optional<glm::vec3> ActorPoses::nodePoint(const FieldActor& actor, std::uint32_t node,
                                               glm::vec3 offset) const {
  const std::optional<glm::mat4> jointSpace = jointSpaceOf(*this, actor, node);
  if (!jointSpace) {
    return std::nullopt;
  }
  const scene::Pose place = heldPlace(actor);
  const glm::mat4 world = glm::rotate(glm::translate(glm::mat4{1.0F}, place.position), place.yaw,
                                      glm::vec3{0.0F, 1.0F, 0.0F});
  // The original's axes: y and z point the other way.
  return glm::vec3{world * *jointSpace * glm::vec4{offset.x, -offset.y, -offset.z, 1.0F}};
}

void ActorPoses::submit(const FieldActor& actor, float alpha, const ActorLook& look) {
  // model.c: renderDigimon draws no bone of a flattened fighter: its paper sprite stands in
  // (addFlatFighterBillboards).
  if (actor.fighter && actor.fighter->flatSprite) {
    return;
  }
  const scene::Pose pose = drawnPose(actor.entity, alpha);
  const glm::vec3 scale = actor.fighter ? look.scale * actor.fighter->scale : look.scale;
  const glm::vec3 rise{0.0F, actor.fighter ? actor.fighter->rise : 0.0F, 0.0F};
  const glm::mat4 world =
      glm::scale(glm::rotate(glm::translate(glm::mat4{1.0F}, pose.position + rise), pose.yaw,
                             glm::vec3{0.0F, 1.0F, 0.0F}),
                 scale);
  std::span<const glm::mat4> joints = drawnJoints(actor);
  std::vector<glm::mat4> kept;
  if (look.hiddenBones != 0) {
    // A left-out bone folds to nothing (its faces collapse onto a point).
    kept.assign(joints.begin(), joints.end());
    constexpr std::size_t Bits = 64;
    for (std::size_t bone = 0; bone < kept.size() && bone < Bits; ++bone) {
      if (((look.hiddenBones >> bone) & 1U) != 0) {
        kept[bone] = glm::mat4{0.0F};
      }
    }
    joints = kept;
  }
  const GroundTint ground = look.additive ? GroundTint{} : characterTint(core_, pose.position);
  // A fighter comes out of the mist as the battle's light comes up.
  const float again = look.overMist ? 1.0F : (actor.fighter ? core_.frame.fightLit : 0.0F);
  core_.models->submit({.model = actor.handle,
                        .world = world,
                        .joints = joints,
                        .tint = look.tint * ground.tint,
                        .lift = look.lift,
                        .pale = ground.pale,
                        .rim = ground.rim,
                        .again = again * core_.frame.shownOverMist,
                        .additive = look.additive});
}

} // namespace dwe::app
