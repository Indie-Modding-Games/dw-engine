#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <SceneComponents.hpp>
#include <ScriptActors.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>

#include "motion/GroundMath.hpp"
#include "script_messages.hpp"

namespace dwe::game::field {

using scene::Transform;

namespace {

// A script's place or turn this big is a jump: it is drawn at once, not slid over a tick.
constexpr float JumpDistance = 50.0F;
constexpr float JumpTurn = std::numbers::pi_v<float> / 4.0F;

} // namespace

std::optional<glm::vec3> clipRootStep(const assets::ClipMotion& clip, std::size_t frame,
                                      float yaw) {
  const std::optional<assets::RootStep> step = clip.stepAt(frame);
  if (!step) {
    return std::nullopt;
  }
  // ApplyMatrixLV by the root's matrix: the model's z along the facing, its x to its side (the
  // battle's tickRootMotion turns the step the same way).
  const glm::vec3 forward = assets::forwardOfYaw(yaw);
  const glm::vec3 side{forward.z, 0.0F, -forward.x};
  return (forward * static_cast<float>(step->forward)) + (side * static_cast<float>(step->side));
}

void ScriptActors::drive(scene::Entity entity, glm::vec3 velocity, ScriptGlide glide) {
  auto& actor = bodies_->world->registry().get_or_emplace<ScriptedActor>(entity);
  actor.velocity = velocity;
  actor.glide = glide;
}

void ScriptActors::place(scene::Entity entity, glm::vec3 position) {
  auto& transform = bodies_->world->registry().get<Transform>(entity);
  const glm::vec3 delta = position - transform.position;
  transform.position = position;
  if (std::hypot(delta.x, delta.z) > JumpDistance) {
    transform.previousPosition = position;
  }
}

void ScriptActors::turn(scene::Entity entity, float yaw) {
  auto& transform = bodies_->world->registry().get<Transform>(entity);
  const float delta = std::remainder(yaw - transform.yaw, 2.0F * std::numbers::pi_v<float>);
  transform.yaw = yaw;
  if (std::abs(delta) > JumpTurn) {
    transform.previousYaw = yaw;
  }
}

void ScriptActors::animate(scene::Entity entity, std::uint32_t clip) {
  core::logDebug(
      "{}", core::formatMessage(script_messages::Clip, static_cast<std::uint32_t>(entity), clip));
  auto& scripted = bodies_->world->registry().get_or_emplace<ScriptedActor>(entity);
  scripted.clip = clip;
  ++scripted.starts;
  moveByClip(entity, clip);
}

void ScriptActors::releaseClip(scene::Entity entity) {
  if (auto* actor = bodies_->world->registry().try_get<ScriptedActor>(entity); actor != nullptr) {
    actor->clip.reset();
  }
  moveByClip(entity, std::nullopt);
}

void ScriptActors::stand(scene::Entity entity) {
  if (auto* actor = bodies_->world->registry().try_get<ScriptedActor>(entity); actor != nullptr) {
    *actor = {};
  }
  moveByClip(entity, std::nullopt);
}

void ScriptActors::moveByClip(scene::Entity entity, std::optional<std::uint32_t> clip) {
  entt::registry& registry = bodies_->world->registry();
  if (!clip) {
    registry.remove<ClipRootMotion>(entity);
    return;
  }
  // anim.c: startAnimation restarts the clip on its first frame with no momentum, even the clip
  // that plays.
  registry.emplace_or_replace<ClipRootMotion>(entity, ClipRootMotion{.clip = *clip});
}

void ScriptActors::holdClipInPlace(scene::Entity entity, bool held) {
  if (auto* motion = bodies_->world->registry().try_get<ClipRootMotion>(entity);
      motion != nullptr) {
    motion->held = held;
  }
}

void ScriptActors::applyClipRootMotion(float seconds) {
  const float frame = bodies_->rules.transition.frameSeconds;
  entt::registry& registry = bodies_->world->registry();
  const auto view = registry.view<ClipRootMotion, const CharacterClipMotions, Transform>();
  for (const auto [entity, motion, motions, transform] : view.each()) {
    if (motions.clips == nullptr) {
      continue;
    }
    const auto clip = motions.clips->find(static_cast<std::int32_t>(motion.clip));
    if (clip == motions.clips->end()) {
      continue;
    }
    // A walk the script drives glides at the clip's ground speed instead; a scripted move adds
    // to the clip's steps (drive). The clip's frames go on either way, as the drawn clip
    // does.
    const auto* scripted = registry.try_get<const ScriptedActor>(entity);
    const bool glides = scripted != nullptr && scripted->velocity != glm::vec3{0.0F} &&
                        scripted->glide == ScriptGlide::ReplacesClipMotion;
    motion.seconds += seconds;
    while (motion.seconds >= frame) {
      motion.seconds -= frame;
      const std::optional<glm::vec3> step =
          clipRootStep(clip->second, motion.frame + 1, transform.yaw);
      if (!step) {
        motion.seconds = 0.0F;
        break;
      }
      ++motion.frame;
      if (!glides && !motion.held) {
        transform.position += *step;
      }
    }
  }
}

std::optional<PlayedClip> ScriptActors::clipOf(scene::Entity entity) const {
  const auto* scripted = bodies_->world->registry().try_get<const ScriptedActor>(entity);
  if (scripted == nullptr || !scripted->clip) {
    return std::nullopt;
  }
  return PlayedClip{.clip = *scripted->clip, .starts = scripted->starts};
}

void ScriptActors::showOwnerClip(scene::Entity entity, std::optional<PlayedClip> clip) {
  entt::registry& registry = bodies_->world->registry();
  if (clip) {
    auto& scripted = registry.get_or_emplace<ScriptedActor>(entity);
    scripted.clip = clip->clip;
    scripted.starts = clip->starts;
    return;
  }
  if (const auto* scripted = registry.try_get<const ScriptedActor>(entity);
      scripted != nullptr && scripted->velocity == glm::vec3{0.0F}) {
    registry.remove<ScriptedActor>(entity);
  }
}

glm::vec2 ScriptActors::clipMomentum(scene::Entity entity) const {
  // anim.c: the momentum is the step of the clip's frame that played last; startAnimation clears
  // it, so a clip on its first frame has none. Only its forward part: entityMoveForward.
  const entt::registry& registry = bodies_->world->registry();
  const auto* motion = registry.try_get<const ClipRootMotion>(entity);
  const auto* motions = registry.try_get<const CharacterClipMotions>(entity);
  if (motion == nullptr || motion->frame == 0 || motions == nullptr || motions->clips == nullptr) {
    return {};
  }
  const auto clip = motions->clips->find(static_cast<std::int32_t>(motion->clip));
  if (clip == motions->clips->end()) {
    return {};
  }
  const std::optional<assets::RootStep> step = clip->second.stepAt(motion->frame);
  if (!step) {
    return {};
  }
  const float yaw = registry.get<const Transform>(entity).yaw;
  return ground(assets::forwardOfYaw(yaw) * static_cast<float>(step->forward));
}

void ScriptActors::tick(float seconds) {
  bodies_->world->registry().view<ScriptedActor, Transform>().each(
      [seconds](const ScriptedActor& actor, Transform& transform) {
        transform.position += actor.velocity * seconds;
      });
  applyClipRootMotion(seconds);
}

} // namespace dwe::game::field
