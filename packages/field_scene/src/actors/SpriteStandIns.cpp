#include "actors/SpriteStandIns.hpp"

#include <AssetId.hpp>
#include <CoreError.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <FieldActor.hpp>
#include <FieldRules.hpp>
#include <FieldSceneMessages.hpp>
#include <MapCamera.hpp>
#include <ModelData.hpp>
#include <RenderMapLayers.hpp>
#include <SceneComponents.hpp>
#include <SceneWorld.hpp>
#include <SpriteCharacters.hpp>
#include <VirtualFileSystem.hpp>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "actors/ActorPoses.hpp"
#include "actors/SpeciesModels.hpp"
#include "light/GroundTint.hpp"
#include "light/TimeOfDayLight.hpp"
#include "scene/FieldCore.hpp"

namespace dwe::app {

namespace {

constexpr std::string_view SpriteCharactersId = "field/sprite_characters";

} // namespace

SpriteCharacterTable loadSpriteCharacters(const assets::VirtualFileSystem& files) {
  auto id = assets::AssetId::parse(SpriteCharactersId);
  if (!id || files.resolve(*id) == nullptr) {
    core::logWarning("{}",
                     core::formatMessage(messages::SpriteCharactersMissing, SpriteCharactersId));
    return {};
  }
  auto bytes = files.read(*id);
  if (!bytes) {
    core::logWarning("{}", core::formatMessage(messages::SpriteCharactersUnreadable,
                                               SpriteCharactersId, bytes.error().message));
    return {};
  }
  auto table = parseSpriteCharacters(
      std::string_view{reinterpret_cast<const char*>(bytes->data()), bytes->size()});
  if (!table) {
    core::logWarning("{}", core::formatMessage(messages::SpriteCharactersUnreadable,
                                               SpriteCharactersId, table.error().message));
    return {};
  }
  return std::move(*table);
}

void SpriteStandIns::setModelCharacters(bool on) {
  if (on == modelCharacters_) {
    return;
  }
  modelCharacters_ = on;
  standInSpriteCharacters(core_.map.document.id);
}

void SpriteStandIns::standInSpriteCharacters(std::string_view mapId) {
  render::MapDepthLayers& layers = core_.mapRenderer->layers();
  for (StandIn& standIn : standIns_) {
    standInFor(std::span{&standIn.character, 1}, layers, false);
    core_.models->remove(standIn.actor->handle);
  }
  standIns_.clear();
  if (!modelCharacters_ || !core_.mapRenderer->hasMap()) {
    return;
  }
  const game::field::NpcRules& rules = core_.field->rules().npc;
  for (const SpriteCharacter& character : spriteCharacterTable_.of(mapId)) {
    const std::string model = speciesModelOf(character.species);
    auto modelId = assets::AssetId::parse(model);
    auto actor = modelId
                     ? speciesModels_.loadActor(NpcCharacter, scene::Entity{},
                                                {.model = model,
                                                 .radius = 0.0F,
                                                 .walkSpeed = rules.walkSpeed,
                                                 .runSpeed = rules.runSpeed,
                                                 .turnSpeed = rules.turnSpeed},
                                                *modelId, MissingClips::Drop)
                     : core::Result<std::unique_ptr<FieldActor>>{std::unexpected{modelId.error()}};
    if (!actor) {
      core::logWarning("{}", core::formatMessage(messages::SpriteCharacterModelMissing,
                                                 character.species, mapId, actor.error().message));
      continue;
    }
    FieldActor& standIn = **actor;
    // The pose its drawing shows when the table names one, else the idle.
    std::optional<std::uint32_t> clip = character.animation;
    if (clip && standIn.model->findClip(*clip) == nullptr) {
      core::logWarning("{}", core::formatMessage(messages::SpriteCharacterClipMissing,
                                                 character.species, mapId, *clip));
      clip.reset();
    }
    if (!clip) {
      clip = standIn.character.clipOf(scene::motionName(scene::Motion::Idle));
      standIn.motion = scene::Motion::Idle;
    }
    if (clip) {
      standIn.motionClip = clip;
      standIn.player->play(*clip, 0.0F);
      if (character.frame && clip == character.animation) {
        // A still drawing of one tick of the clip: the model holds that pose.
        const assets::AnimationClip& played = *standIn.player->clip();
        const float ticksPerSecond =
            played.ticksPerSecond > 0 ? static_cast<float>(played.ticksPerSecond) : 1.0F;
        static_cast<void>(
            standIn.player->advance(static_cast<float>(*character.frame) / ticksPerSecond));
        standIn.player->setSpeed(0.0F);
      }
    }
    standInFor(std::span{&character, 1}, layers, true);
    standIns_.push_back({.character = character, .actor = std::move(*actor)});
  }
}

void SpriteStandIns::drawSpriteCharacters(double animationSeconds) {
  // A stage camera draws neither the background nor its sprites.
  if (standIns_.empty() || core_.stage.camera) {
    return;
  }
  const render::MapDepthLayers& layers = core_.mapRenderer->layers();
  const render::MapCamera& camera = core_.mapRenderer->camera();
  for (StandIn& standIn : standIns_) {
    if (!shows(standIn.character, layers)) {
      continue;
    }
    const std::optional<SpriteCharacterPlace> place = placeOf(standIn.character, layers, camera);
    if (!place) {
      continue;
    }
    FieldActor& actor = *standIn.actor;
    static_cast<void>(actor.player->advance(static_cast<float>(animationSeconds)));
    const glm::mat4 world = glm::rotate(glm::translate(glm::mat4{1.0F}, place->feet), place->yaw,
                                        glm::vec3{0.0F, 1.0F, 0.0F});
    const std::optional<float> additive = standIn.character.additive;
    const glm::vec4 strength{glm::vec3{additive.value_or(1.0F)}, 1.0F};
    const GroundTint ground = additive ? GroundTint{} : characterTint(core_, place->feet);
    core_.models->submit({.model = actor.handle,
                          .world = world,
                          .joints = actorPoses_.drawnJoints(actor),
                          .tint = timeOfDayLight_.sceneryTint() * strength * ground.tint,
                          .pale = ground.pale,
                          .rim = ground.rim,
                          .additive = additive.has_value()});
  }
}

void SpriteStandIns::loadTable() {
  spriteCharacterTable_ = loadSpriteCharacters(*core_.files);
}

} // namespace dwe::app
