#include "field/coop/CoopBodies.hpp"

#include <AssetId.hpp>
#include <CoreError.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <Field.hpp>
#include <SceneComponents.hpp>
#include <SceneWorld.hpp>

#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "battle_motion.hpp"
#include "core/ui/Messages.hpp"
#include "field/actors/FieldActor.hpp"
#include "field/actors/FieldCast.hpp"
#include "field/actors/SpeciesModels.hpp"
#include "field/actors/SpriteStandIns.hpp"
#include "field/coop/CoopBody.hpp"
#include "field/scene/FieldCore.hpp"

namespace dwe::app {

namespace {

// anim.c: startAnimation switches clips at once, for the player, the partner and the NPCs alike;
// the partner ends a clip's pass before its walk changes (partner.c: partnerTickWalking, in
// game::field::PartnerFollow), which is what keeps it from popping.
constexpr float ClipFadeSeconds = 0.0F;

} // namespace

core::Result<void> CoopBodies::addCoopGuest(game::field::PlayerId id,
                                            std::string_view partnerSpecies) {
  if (id == game::field::HostPlayerId) {
    return core::fail("the host is no guest of its own field");
  }
  CoopBody& body = cast_.coopBodies[id];
  body.fieldBody = true;
  if (!core_.field->actors().guests().player(id)) {
    if (auto added = addCoopGuestPlayer(id, body); !added) {
      cast_.coopBodies.erase(id);
      return added;
    }
  }
  CoopPartner& partner = body.partner;
  if (partnerSpecies.empty() || (partner.actor && partner.species == partnerSpecies))
    return {};
  const std::string drawn = speciesModels_.drawnSpeciesOf(partnerSpecies);
  const float scale =
      speciesModelsState_.speciesScale ? speciesModelsState_.speciesScale(drawn) : 1.0F;
  const float radius =
      speciesModelsState_.speciesRadius ? speciesModelsState_.speciesRadius(drawn) * scale : 0.0F;
  auto added = core_.field->actors().guests().addPartner(id, speciesModelOf(drawn), radius);
  if (!added)
    return added;
  const auto entity = core_.field->actors().guests().partnerEntity(id);
  if (!entity)
    return core::fail("cooperative guest partner has no field entity");
  if (auto loaded = loadCoopPartner(partner, *entity, partnerSpecies); !loaded)
    return loaded;
  partner.shown = true;
  // It walks by its clips' root motion, as the host's partner does.
  return core_.field->actors().guests().addPartner(id, speciesModelOf(drawn), radius,
                                                   battleClipsOf(*partner.actor->model));
}

void CoopBodies::removeCoopPlayer(game::field::PlayerId id) {
  const auto found = cast_.coopBodies.find(id);
  if (found == cast_.coopBodies.end()) {
    return;
  }
  CoopBody& body = found->second;
  for (FieldActor* actor : {body.player.get(), body.partner.actor.get()}) {
    if (actor == nullptr) {
      continue;
    }
    core_.models->remove(actor->handle);
    // A field body's entities are the field's, which takes them with the player.
    if (!body.fieldBody) {
      core_.world.destroy(actor->entity);
    }
  }
  if (body.fieldBody) {
    core_.field->actors().guests().remove(id);
  }
  cast_.coopBodies.erase(found);
}

void CoopBodies::showCoopGuest(game::field::PlayerId id, bool shown) {
  const auto found = cast_.coopBodies.find(id);
  if (found == cast_.coopBodies.end() || !found->second.fieldBody || !found->second.player) {
    return;
  }
  CoopBody& body = found->second;
  body.shown = shown;
  if (body.partner.actor && !body.partner.actor->fighter) {
    body.partner.shown = shown;
  }
}

core::Result<void> CoopBodies::presentCoopPlayer(
    game::field::PlayerId id, std::optional<game::field::CharacterState> state,
    std::optional<game::field::CharacterState> partner, std::string_view partnerSpecies,
    std::optional<game::field::PlayedClip> playerClip,
    std::optional<game::field::PlayedClip> partnerClip) {
  CoopBody& body = cast_.coopBodies[id];
  if (body.fieldBody) {
    return core::fail("a co-op field body is not presented");
  }
  body.shown = false;
  // A battle holds this player's partner on this screen (setBattlePartner): the battle places it.
  if (body.partner.actor && body.partner.actor->fighter) {
    partner.reset();
  } else {
    body.partner.shown = false;
  }
  if (state) {
    if (!body.player) {
      const scene::Entity entity = core_.world.create();
      core_.world.registry().emplace<scene::Transform>(entity);
      core_.world.registry().emplace<scene::AnimationIntent>(entity);
      core_.world.registry().emplace<scene::ModelRef>(entity, core_.field->rules().player.model);
      auto actor = speciesModels_.loadActor(PlayerCharacter, entity, core_.field->rules().player);
      if (!actor) {
        core_.world.destroy(entity);
        return std::unexpected{actor.error()};
      }
      body.player = std::move(*actor);
    }
    placeCoopProxy(body.player->entity, *state, playerClip);
    body.shown = true;
  }
  CoopPartner& drawn = body.partner;
  // A species whose model failed once is not loaded again every frame.
  if (!partner || partnerSpecies.empty() || drawn.failedSpecies == partnerSpecies)
    return {};
  if (!drawn.actor || drawn.species != partnerSpecies) {
    const bool fresh = !drawn.actor;
    const scene::Entity entity = fresh ? core_.world.create() : drawn.actor->entity;
    if (fresh) {
      core_.world.registry().emplace<scene::Transform>(entity);
      core_.world.registry().emplace<scene::AnimationIntent>(entity);
    }
    core_.world.registry().emplace_or_replace<scene::ModelRef>(
        entity, speciesModelOf(speciesModels_.drawnSpeciesOf(partnerSpecies)));
    if (auto loaded = loadCoopPartner(drawn, entity, partnerSpecies); !loaded) {
      if (fresh)
        core_.world.destroy(entity);
      drawn.failedSpecies = std::string{partnerSpecies};
      return loaded;
    }
  }
  placeCoopProxy(drawn.actor->entity, *partner, partnerClip);
  drawn.shown = true;
  return {};
}

std::string_view CoopBodies::coopPartnerSpecies(game::field::PlayerId id) const {
  const CoopPartner* partner = cast_.coopPartnerOf(id);
  return partner != nullptr && partner->actor ? std::string_view{partner->species}
                                              : std::string_view{};
}

bool CoopBodies::playCoopPlayerClip(game::field::PlayerId id, std::optional<std::uint32_t> clip) {
  const auto found = cast_.coopBodies.find(id);
  if (found == cast_.coopBodies.end() || !found->second.player) {
    return false;
  }
  CoopBody& body = found->second;
  FieldActor& actor = *body.player;
  body.sceneClip = clip.has_value();
  if (clip == actor.heldClip) {
    return true;
  }
  actor.heldClip = clip;
  if (clip) {
    if (!actor.player->play(*clip, ClipFadeSeconds)) {
      core::logWarning("{}", core::formatMessage(messages::NoPlayerClip, *clip));
    }
  } else {
    actor.motion.reset();
  }
  return true;
}

bool CoopBodies::coopPlayerClipPlayedThrough(game::field::PlayerId id) const {
  const auto found = cast_.coopBodies.find(id);
  if (found == cast_.coopBodies.end() || !found->second.player) {
    return true;
  }
  const FieldActor& actor = *found->second.player;
  return !actor.heldClip || actor.player->playedThrough();
}

core::Result<void> CoopBodies::addCoopGuestPlayer(game::field::PlayerId id, CoopBody& body) {
  if (auto added = core_.field->actors().guests().addNearHost(id); !added) {
    return added;
  }
  const auto entity = core_.field->actors().guests().playerEntity(id);
  if (!entity)
    return core::fail("cooperative guest has no field entity");
  auto actor = speciesModels_.loadActor(PlayerCharacter, *entity, core_.field->rules().player);
  if (!actor) {
    core_.field->actors().guests().remove(id);
    return std::unexpected{actor.error()};
  }
  body.player = std::move(*actor);
  body.shown = true;
  return {};
}

void CoopBodies::placeCoopProxy(scene::Entity entity, const game::field::CharacterState& state,
                                std::optional<game::field::PlayedClip> clip) {
  core_.field->stage().script().showOwnerClip(entity, clip);
  // The state is already smoothed for this frame, so the transform draws it as it is.
  auto& transform = core_.world.registry().get<scene::Transform>(entity);
  transform.position = state.position;
  transform.yaw = state.yaw;
  transform.previousPosition = state.position;
  transform.previousYaw = state.yaw;
  core_.world.registry().get<scene::AnimationIntent>(entity).motion = state.motion;
}

core::Result<void> CoopBodies::loadCoopPartner(CoopPartner& partner, scene::Entity entity,
                                               std::string_view species) {
  const std::string drawn = speciesModels_.drawnSpeciesOf(species);
  auto model = assets::AssetId::parse(speciesModelOf(drawn));
  if (!model)
    return std::unexpected{model.error()};
  const ClipStandIns standIns =
      speciesModelsState_.speciesClips ? speciesModelsState_.speciesClips(drawn) : ClipStandIns{};
  auto actor = speciesModels_.loadActor(PartnerCharacter, entity, speciesModelsState_.partnerMover,
                                        *model, MissingClips::StandIn, standIns, drawn);
  if (!actor)
    return std::unexpected{actor.error()};
  if (partner.actor)
    core_.models->remove(partner.actor->handle);
  partner.actor = std::move(*actor);
  partner.species = std::string{species};
  partner.scale = speciesModelsState_.speciesScale ? speciesModelsState_.speciesScale(drawn) : 1.0F;
  return {};
}

} // namespace dwe::app
