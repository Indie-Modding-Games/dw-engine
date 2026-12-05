#include "story_stage.hpp"

#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <Field.hpp>
#include <FieldNpcs.hpp>
#include <MapDocument.hpp>
#include <SceneComponents.hpp>

#include <cstdint>
#include <string_view>
#include <utility>

#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"
#include "story/props/StoryCharacters.hpp"

namespace dwe::app {

namespace {

using game::story::PartnerScriptId;
using game::story::PlayerScriptId;

// The move slots of the player and the partner (script_value.c: scriptIdToEntityId).
constexpr std::int64_t PlayerSlot = 0;
constexpr std::int64_t PartnerSlot = 1;

// The field has no NPCs yet: their slice brings them.
constexpr std::string_view NoNpcOrigin =
    "[port:story-stage] reset_entity_origin (overworld.c:1829 resetEntityOrigin): no NPC {} on "
    "the field yet, nothing to reset";

std::optional<scene::Entity> entityOf(const FieldFeature& scene, std::int64_t character) {
  return storyCharacter(scene.field(), character);
}

// An NPC's place in the world (the player and the partner have theirs in the field).
std::optional<scene::Transform> npcTransform(const FieldFeature& scene, std::int64_t character) {
  if (character == PlayerScriptId || character == PartnerScriptId) {
    return std::nullopt;
  }
  const auto entity = entityOf(scene, character);
  if (!entity) {
    return std::nullopt;
  }
  return scene.queries().world().registry().get<scene::Transform>(*entity);
}

} // namespace

std::optional<std::int64_t> StoryStage::slotOf(std::int64_t character) const {
  if (character == PlayerScriptId) {
    return PlayerSlot;
  }
  if (character == PartnerScriptId) {
    return PartnerSlot;
  }
  // An NPC's slot is its instance, 2 + its record's slot (script_value.c: scriptIdToEntityId).
  if (!std::in_range<std::int32_t>(character)) {
    return std::nullopt;
  }
  const auto instance =
      scene_->field().npcs().roster().instanceOf(static_cast<std::int32_t>(character));
  if (!instance) {
    return std::nullopt;
  }
  return static_cast<std::int64_t>(*instance);
}

glm::vec3 StoryStage::position(std::int64_t character) const {
  if (const auto placed = npcTransform(*scene_, character)) {
    return placed->position;
  }
  const game::field::Field& field = scene_->field();
  return character == PartnerScriptId ? field.actors().partner().state().position
                                      : field.actors().host().state().position;
}

float StoryStage::yaw(std::int64_t character) const {
  if (const auto placed = npcTransform(*scene_, character)) {
    return placed->yaw;
  }
  const game::field::Field& field = scene_->field();
  return character == PartnerScriptId ? field.actors().partner().state().yaw
                                      : field.actors().host().state().yaw;
}

void StoryStage::turn(std::int64_t character, float yaw) {
  if (const auto entity = entityOf(*scene_, character)) {
    scene_->field().stage().script().turn(*entity, yaw);
  }
}

void StoryStage::place(std::int64_t character, glm::vec3 position) {
  if (const auto entity = entityOf(*scene_, character)) {
    scene_->field().stage().script().place(*entity, position);
  }
}

void StoryStage::drive(std::int64_t character, glm::vec3 velocity, game::story::Glide glide) {
  if (const auto entity = entityOf(*scene_, character)) {
    scene_->field().stage().script().drive(*entity, velocity,
                                           glide == game::story::Glide::Walk
                                               ? game::field::ScriptGlide::ReplacesClipMotion
                                               : game::field::ScriptGlide::AddsToClipMotion);
  }
}

void StoryStage::animate(std::int64_t character, std::int64_t animation) {
  // overworld.c: setActiveAnim: an NPC's script animation keeps its own tick off it.
  if (character != PlayerScriptId && character != PartnerScriptId) {
    const bool held =
        std::in_range<std::int32_t>(character) && std::in_range<std::int32_t>(animation) &&
        animation >= 0 &&
        scene_->field().npcs().scripts().setScriptedAnimation(static_cast<std::int32_t>(character),
                                                              static_cast<std::int32_t>(animation));
    const auto entity = held ? entityOf(*scene_, character) : std::nullopt;
    // Holding the NPC's AI does not start its visible clip. Use the same playback path as the
    // player and partner; animation zero hands playback back to the NPC's motion.
    if (entity && animation == 0) {
      scene_->field().stage().script().releaseClip(*entity);
    } else if (entity) {
      scene_->field().stage().script().animate(*entity, static_cast<std::uint32_t>(animation));
    }
    return;
  }
  if (const auto entity = entityOf(*scene_, character); entity && animation >= 0) {
    scene_->field().stage().script().animate(*entity, static_cast<std::uint32_t>(animation));
  }
}

float StoryStage::groundSpeed(std::int64_t character, std::int64_t animation) const {
  const auto entity = entityOf(*scene_, character);
  if (!entity || animation < 0) {
    return 0.0F;
  }
  return scene_->parts().actors.actorAnimation.clipGroundSpeed(
      *entity, static_cast<std::uint32_t>(animation));
}

float StoryStage::fieldSpeed(std::int64_t character, bool running) const {
  const auto entity = entityOf(*scene_, character);
  return entity ? scene_->parts().actors.actorAnimation.moverSpeed(*entity, running) : 0.0F;
}

bool StoryStage::wouldTouchCharacter(std::int64_t character) const {
  // map.c: entityCheckCollision steps the character forward and tests every other character.
  const auto entity = entityOf(*scene_, character);
  return entity && scene_->field().actors().spacing().scriptWalkBumps(*entity);
}

void StoryStage::panCamera(glm::vec3 focus, float seconds) {
  scene_->field().stage().camera().pan(focus, seconds);
}

bool StoryStage::cameraPanning() const {
  return scene_->field().stage().camera().panning();
}

void StoryStage::shiftCamera(glm::vec3 by) {
  scene_->field().stage().camera().shift(by);
}

void StoryStage::resetOrigin(std::int64_t character) {
  // Only NPCs have an origin to reset; the player and the partner are never NPCs.
  core::logDebug("{}", core::formatMessage(NoNpcOrigin, character));
}

bool StoryStage::turnMapObject(std::int64_t object, std::int64_t direction) {
  return scene_->field().stage().objects().turnByScript(object, direction);
}

std::optional<glm::ivec2> StoryStage::mapSpritePosition(std::int64_t object) const {
  if (object < 0) {
    return std::nullopt;
  }
  const std::optional<glm::vec2> position =
      scene_->parts().view.camera.mapLayers().position(static_cast<std::size_t>(object));
  if (!position) {
    return std::nullopt;
  }
  return glm::ivec2{glm::round(*position)};
}

void StoryStage::placeMapSprite(std::int64_t object, glm::ivec2 position) {
  if (object >= 0) {
    scene_->parts().view.camera.mapLayers().setPosition(static_cast<std::size_t>(object),
                                                        glm::vec2{position});
  }
}

} // namespace dwe::app
