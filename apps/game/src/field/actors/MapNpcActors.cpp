#include "field/actors/MapNpcActors.hpp"

#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/clip_motion.hpp>
#include <dwe/core/error.hpp>
#include <dwe/core/log.hpp>
#include <dwe/game/field/field.hpp>
#include <dwe/game/field/npcs.hpp>
#include <dwe/game/field/rules.hpp>
#include <dwe/scene/components.hpp>
#include <dwe/scene/world.hpp>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "battle_motion.hpp"
#include "field/actors/ActorAnimation.hpp"
#include "field/actors/ActorPoses.hpp"
#include "field/actors/ClipSounds.hpp"
#include "field/actors/FieldActor.hpp"
#include "field/actors/FieldCast.hpp"
#include "field/actors/GoneActors.hpp"
#include "field/actors/SpeciesModels.hpp"
#include "field/light/TimeOfDayLight.hpp"
#include "field/scene/FieldCore.hpp"
#include "place_command.hpp"

namespace dwe::app {

bool MapNpcActors::place(const Placement& placement) {
  std::optional<scene::Entity> entity;
  switch (placement.who) {
  case Placement::Who::Player:
    entity = core_.field->playerEntity();
    break;
  case Placement::Who::Partner:
    entity = core_.field->partnerEntity();
    break;
  case Placement::Who::Npc:
    entity = core_.field->npcs().entityOf(placement.npc);
    break;
  }
  if (!entity) {
    return false;
  }
  const float height = core_.world.registry().get<scene::Transform>(*entity).position.y;
  core_.field->placeAt(*entity, {placement.ground.x, height, placement.ground.y}, placement.yaw);
  if (placement.clip) {
    core_.field->playPartnerFrom(placement.clip->id,
                                 static_cast<std::size_t>(placement.clip->frame),
                                 {.x = placement.clip->fractionX, .z = placement.clip->fractionZ});
  }
  return true;
}

void MapNpcActors::followNpcs() {
  forgetGoneNpcs();

  const game::field::NpcRules& rules = core_.field->rules().npc;
  const auto view = core_.world.registry().view<const game::field::NpcTag, const scene::ModelRef>();
  for (const auto [entity, tag, modelRef] : view.each()) {
    if (std::ranges::contains(cast_.npcActors, entity, &FieldActor::entity) ||
        std::ranges::contains(cast_.npcsNotShown, entity)) {
      continue;
    }
    auto model = assets::AssetId::parse(modelRef.asset);
    auto actor = model ? speciesModels_.loadActor(NpcCharacter, entity,
                                                  {.model = modelRef.asset,
                                                   .radius = 0.0F,
                                                   .walkSpeed = rules.walkSpeed,
                                                   .runSpeed = rules.runSpeed,
                                                   .turnSpeed = rules.turnSpeed},
                                                  *model, MissingClips::Drop)
                       : core::Result<std::unique_ptr<FieldActor>>{std::unexpected{model.error()}};
    if (!actor) {
      core::logWarning("field: the NPC with script id {} is not drawn: {}", tag.scriptId,
                       actor.error().message);
      cast_.npcsNotShown.push_back(entity);
      continue;
    }
    // Its clips' root motion, which carries it while a script plays one (anim.c: tickAnimation).
    core_.world.registry().emplace_or_replace<game::field::CharacterClipMotions>(
        entity, std::make_shared<const assets::ClipMotions>(battleClipsOf(*(*actor)->model)));
    cast_.npcActors.push_back(std::move(*actor));
  }
  // overworld.c: NPCEntityTickOverworld ends with entity.isOnScreen = !entityIsOffScreen(entity,
  // 0x140, 0xf0); the next tick's collisions leave out the NPCs off screen (utils2.c:
  // isInvisible), like Etemon waiting up in his tree over the door of mayo04a.
  for (const std::unique_ptr<FieldActor>& actor : cast_.npcActors) {
    core_.field->npcs().setOnScreen(actor->entity, clipSounds_.onScreen(*actor));
  }
}

void MapNpcActors::forgetGoneNpcs() {
  dropGoneActors(cast_.npcActors, core_.world,
                 [this](const FieldActor& actor) { core_.models->remove(actor.handle); });
  std::erase_if(cast_.npcsNotShown,
                [this](scene::Entity entity) { return !core_.world.alive(entity); });
}

void MapNpcActors::drawNpcs(double animationSeconds, float alpha) {
  for (const std::unique_ptr<FieldActor>& actor : cast_.npcActors) {
    if (!core_.world.alive(actor->entity)) {
      continue;
    }
    if (std::ranges::contains(cast_.hiddenNpcs, actor->entity)) {
      // Its clip runs on while it is not drawn.
      actorAnimation_.animate(*actor, animationSeconds);
      continue;
    }
    actorAnimation_.animate(*actor, animationSeconds);
    clipSounds_.playClipSounds(*actor);
    actorPoses_.submit(*actor, alpha, {.tint = timeOfDayLight_.sceneryTint()});
  }
}

void MapNpcActors::drawShownNpc(double animationSeconds, float alpha) {
  if (!core_.stage.shownNpc) {
    return;
  }
  for (const std::unique_ptr<FieldActor>& actor : cast_.npcActors) {
    if (actor->entity == *core_.stage.shownNpc && core_.world.alive(actor->entity)) {
      actorAnimation_.animate(*actor, animationSeconds);
      clipSounds_.playClipSounds(*actor);
      if (!core_.stage.shownNpcWired) {
        actorPoses_.submit(*actor, alpha, {});
      }
    }
  }
}

} // namespace dwe::app
