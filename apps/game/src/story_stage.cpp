#include "story_stage.hpp"

#include <dwe/assets/map_document.hpp>
#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>
#include <dwe/game/field/field.hpp>
#include <dwe/game/field/npcs.hpp>
#include <dwe/scene/components.hpp>

#include <cstdint>
#include <string_view>
#include <utility>

#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"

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

} // namespace

void StoryStage::freeze() {
  scene_->field().holdForScript(true);
}

void StoryStage::release() {
  scene_->field().holdForScript(false);
}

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
  const auto instance = scene_->field().npcs().instanceOf(static_cast<std::int32_t>(character));
  if (!instance) {
    return std::nullopt;
  }
  return static_cast<std::int64_t>(*instance);
}

// tamer.c: getEntityFromScriptId: 0xFD is the player, 0xFC the partner, any other id the map's NPC
// that has it.
std::optional<scene::Entity> StoryStage::entityOf(std::int64_t character) const {
  const game::field::Field& field = scene_->field();
  if (character == PlayerScriptId) {
    return field.playerEntity();
  }
  if (character == PartnerScriptId) {
    return field.partnerEntity();
  }
  if (!std::in_range<std::int32_t>(character)) {
    return std::nullopt;
  }
  return field.npcs().entityOf(static_cast<std::int32_t>(character));
}

std::optional<scene::Transform> StoryStage::npcTransform(std::int64_t character) const {
  if (character == PlayerScriptId || character == PartnerScriptId) {
    return std::nullopt;
  }
  const auto entity = entityOf(character);
  if (!entity) {
    return std::nullopt;
  }
  return scene_->queries().world().registry().get<scene::Transform>(*entity);
}

glm::vec3 StoryStage::position(std::int64_t character) const {
  if (const auto placed = npcTransform(character)) {
    return placed->position;
  }
  const game::field::Field& field = scene_->field();
  return character == PartnerScriptId ? field.partner().position : field.player().position;
}

float StoryStage::yaw(std::int64_t character) const {
  if (const auto placed = npcTransform(character)) {
    return placed->yaw;
  }
  const game::field::Field& field = scene_->field();
  return character == PartnerScriptId ? field.partner().yaw : field.player().yaw;
}

void StoryStage::turn(std::int64_t character, float yaw) {
  if (const auto entity = entityOf(character)) {
    scene_->field().turnByScript(*entity, yaw);
  }
}

void StoryStage::place(std::int64_t character, glm::vec3 position) {
  if (const auto entity = entityOf(character)) {
    scene_->field().placeByScript(*entity, position);
  }
}

void StoryStage::drive(std::int64_t character, glm::vec3 velocity, game::story::Glide glide) {
  if (const auto entity = entityOf(character)) {
    scene_->field().driveByScript(*entity, velocity,
                                  glide == game::story::Glide::Walk
                                      ? game::field::ScriptGlide::ReplacesClipMotion
                                      : game::field::ScriptGlide::AddsToClipMotion);
  }
}

void StoryStage::animate(std::int64_t character, std::int64_t animation) {
  // overworld.c: setActiveAnim: an NPC's script animation keeps its own tick off it.
  if (character != PlayerScriptId && character != PartnerScriptId) {
    if (std::in_range<std::int32_t>(character) && std::in_range<std::int32_t>(animation) &&
        animation >= 0 &&
        scene_->field().npcs().setScriptedAnimation(static_cast<std::int32_t>(character),
                                                    static_cast<std::int32_t>(animation))) {
      if (const auto entity = entityOf(character)) {
        // Holding the NPC's AI does not start its visible clip. Use the same playback path as
        // the player and partner; animation zero hands playback back to the NPC's motion.
        if (animation == 0) {
          scene_->field().releaseClipByScript(*entity);
        } else {
          scene_->field().animateByScript(*entity, static_cast<std::uint32_t>(animation));
        }
      }
    }
    return;
  }
  if (const auto entity = entityOf(character); entity && animation >= 0) {
    scene_->field().animateByScript(*entity, static_cast<std::uint32_t>(animation));
  }
}

float StoryStage::groundSpeed(std::int64_t character, std::int64_t animation) const {
  const auto entity = entityOf(character);
  if (!entity || animation < 0) {
    return 0.0F;
  }
  return scene_->parts().actors.actorAnimation.clipGroundSpeed(
      *entity, static_cast<std::uint32_t>(animation));
}

float StoryStage::fieldSpeed(std::int64_t character, bool running) const {
  const auto entity = entityOf(character);
  return entity ? scene_->parts().actors.actorAnimation.moverSpeed(*entity, running) : 0.0F;
}

bool StoryStage::wouldTouchCharacter(std::int64_t character) const {
  // map.c: entityCheckCollision steps the character forward and tests every other character.
  const auto entity = entityOf(character);
  return entity && scene_->field().scriptWalkBumps(*entity);
}

void StoryStage::panCamera(glm::vec3 focus, float seconds) {
  scene_->field().panCameraByScript(focus, seconds);
}

bool StoryStage::cameraPanning() const {
  return scene_->field().cameraPanning();
}

void StoryStage::shiftCamera(glm::vec3 by) {
  scene_->field().shiftCameraByScript(by);
}

void StoryStage::resetOrigin(std::int64_t character) {
  // Only NPCs have an origin to reset; the player and the partner are never NPCs.
  core::logDebug("{}", core::formatMessage(NoNpcOrigin, character));
}

bool StoryStage::turnMapObject(std::int64_t object, std::int64_t direction) {
  return scene_->field().turnMapObjectByScript(object, direction);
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
