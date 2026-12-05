#include "field/battle/FieldFighters.hpp"

#include <AssetId.hpp>
#include <ContentId.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <DigimonTable.hpp>
#include <Field.hpp>
#include <FieldGrid.hpp>
#include <FieldRules.hpp>
#include <MapDocument.hpp>
#include <SceneComponents.hpp>
#include <SceneWorld.hpp>

#include <glm/vec2.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/ui/Messages.hpp"
#include "field/actors/ClipSounds.hpp"
#include "field/actors/FieldActor.hpp"
#include "field/actors/FieldCast.hpp"
#include "field/actors/MapNpcActors.hpp"
#include "field/actors/PartnerFollowLook.hpp"
#include "field/actors/SpeciesModels.hpp"
#include "field/battle/BattleGlide.hpp"
#include "field/battle/BattleVisuals.hpp"
#include "field/battle/TechniqueEffects.hpp"
#include "field/scene/FieldCore.hpp"
#include "field/sprites/ItemSprites.hpp"
#include "fighter_figure.hpp"

namespace dwe::app {

namespace {

// anim.c: startAnimation switches clips at once.
constexpr float FighterClipFadeSeconds = 0.0F;
// A stage fighter is drawn as its species with models/partner's animations, as an NPC is
// (MapNpcActors.cpp), from the species' folder (story_npcs.cpp: speciesModel).

} // namespace

// The battle moves the fighter's entity itself (battle_main.c: the fighters' positions and
// rotations are their entities'), so the field finds it where the battle left it.
bool FieldFighters::holdFighter(std::optional<std::int32_t> npc, const FighterFigure& figure) {
  FieldActor* actor = cast_.fighterActor(npc);
  if (actor == nullptr) {
    return false;
  }
  if (figure.ranOff) {
    letGoRanOff(*actor, npc);
    return true;
  }
  auto& transform = core_.world.registry().get<scene::Transform>(actor->entity);
  scene::beginTick(transform);
  transform.position.x = figure.x;
  transform.position.z = figure.z;
  transform.yaw = figure.yaw;
  // Smooth motion draws it gliding to its frame's place (battle_glide.hpp); the first hold puts it
  // there.
  actor->fighterGlide.moveTo({.position = transform.position, .yaw = transform.yaw});
  const bool starts = !actor->fighter || actor->fighter->clip != figure.clip ||
                      actor->fighter->starts != figure.starts;
  if (!actor->fighter) {
    actor->shownWhenHeld = actor == cast_.playerActor.get() || clipSounds_.onScreen(*actor);
    core::logDebug("[port:battle] loadBattleData (btl.c:412): entity {} vabId {}, isOnScreen {}",
                   static_cast<std::uint32_t>(actor->entity), figure.soundSlot,
                   actor->shownWhenHeld ? 1 : 0);
  }
  // btl.c: loadBattleData sets the enemies' stats.current.vabId, which they keep after it.
  actor->soundSlot = figure.soundSlot;
  actor->fighter = figure;
  actor->fighterSlot = npc;
  if (!starts) {
    return true;
  }
  // The field's motion picks its clip again once the battle lets go.
  actor->motion.reset();
  if (actor->player->play(figure.clip, FighterClipFadeSeconds)) {
    core::logDebug("[port:battle] startAnimation (anim.c:201): entity {} plays battle clip {:#x}{}",
                   static_cast<std::uint32_t>(actor->entity), figure.clip,
                   figure.frozen ? " on its first frame" : "");
  } else {
    core::logWarning("{}", core::formatMessage(messages::FighterClipMissing, figure.clip,
                                               actor->character.model.str()));
  }
  return true;
}

void FieldFighters::releaseFighters(bool fixedFight) {
  // A fight can end with a fighter on ground the field will not let an NPC stand on: inside a
  // wall it crossed thin, behind a counter, past the map's edge. NPCs never move on their own, so
  // there the player cannot reach them again (the off-map fighters of #163): put the NPC back at
  // its record's spot, where the map loaded it (an engine improvement,
  // apps/docs/modules/game/battle.md). A fixed fight's enemies stay for the scene that follows.
  const auto standOnFreeGround = [this, fixedFight](std::size_t slot, scene::Entity entity) {
    const assets::MapNpc* record = core_.field->npcs().roster().record(slot);
    if (record == nullptr || !record->digimon || !speciesModelsState_.speciesRadius) {
      return;
    }
    auto& transform = core_.world.registry().get<scene::Transform>(entity);
    const auto spot =
        game::field::releasedNpcSpot(core_.field->terrain().collision(),
                                     {.at = transform.position,
                                      .home = assets::toWorldPosition(record->position),
                                      .radius = speciesModelsState_.speciesRadius(*record->digimon),
                                      .keptForScene = fixedFight});
    if (!spot) {
      return;
    }
    core::logWarning(
        "[port:battle] the fight left the NPC in slot {} at ({:.0f}, {:.0f}), not free ground; it stands at "
        "its record's spot again ({:.0f}, {:.0f})",
        slot, transform.position.x, transform.position.z, spot->x, spot->z);
    transform.position = *spot;
  };
  const auto release = [this, &standOnFreeGround](FieldActor& actor) {
    if (!letGo(actor)) {
      return;
    }
    // The battle moved it: an NPC's path starts over from where it stands (the engine's, as a
    // hold does), so it does not head back to a waypoint target it had before the fight.
    if (const auto slot = core_.field->npcs().roster().slotOf(actor.entity)) {
      standOnFreeGround(*slot, actor.entity);
      static_cast<void>(core_.field->npcs().scripts().restartPathAt(*slot));
    }
  };
  release(*cast_.partnerActor);
  for (auto& [id, body] : cast_.coopBodies) {
    if (body.partner.actor) {
      release(*body.partner.actor);
    }
  }
  // The NPCs that ran off left the map at the intro's end (battle_setup.c:316) while the field
  // did not tick: the battle's hold on them went with them, so there is nothing to give back.
  mapNpcActors_.forgetGoneNpcs();
  for (const std::unique_ptr<FieldActor>& actor : cast_.npcActors) {
    release(*actor);
  }
  for (const auto& [id, actor] : cast_.stageFighters) {
    release(*actor);
  }
  // The partner stands again with a new wait before its gestures.
  partnerFollowLookState_.partnerLook = {};
  core_.frame.fighterSecondsDue = 0.0;
  // The player is no obstacle in battle (as in the original), so the partner may end the fight on
  // the player: the release rule sets whoever stands in someone apart.
  core_.field->actors().spacing().releaseHandoff("battle");
  core::logDebug("[port:battle] BTL_battleMain (battle_main.c:778): the field takes the fighters "
                 "back where they stand");
}

std::vector<HeldFigure> FieldFighters::heldFigures() const {
  std::vector<HeldFigure> held;
  const FieldActor* fighting = cast_.battlePartnerActor();
  if (fighting != nullptr && fighting->fighter) {
    held.push_back({.npc = std::nullopt, .figure = *fighting->fighter});
  }
  // The co-op allies: the partners other than the fighting one that a battle holds.
  const auto ally = [&](const FieldActor* actor) {
    if (actor != nullptr && actor != fighting && actor->fighter && actor->fighterSlot &&
        *actor->fighterSlot < -1) {
      held.push_back({.npc = actor->fighterSlot, .figure = *actor->fighter});
    }
  };
  ally(cast_.partnerActor.get());
  for (const auto& [id, body] : cast_.coopBodies) {
    ally(body.partner.actor.get());
  }
  for (const std::unique_ptr<FieldActor>& actor : cast_.npcActors) {
    if (!actor->fighter) {
      continue;
    }
    if (const auto slot = core_.field->npcs().roster().slotOf(actor->entity)) {
      held.push_back({.npc = static_cast<std::int32_t>(*slot), .figure = *actor->fighter});
    }
  }
  return held;
}

void FieldFighters::settleActors(double seconds) {
  core_.field->actors().timing().settle();
  core_.frame.tickSeconds = seconds;
  const auto glide = [seconds](FieldActor& actor) {
    if (actor.fighter) {
      actor.fighterGlide.advance(seconds);
    }
  };
  glide(*cast_.partnerActor);
  for (auto& [id, body] : cast_.coopBodies) {
    if (body.partner.actor) {
      glide(*body.partner.actor);
    }
  }
  for (const auto& actor : cast_.npcActors) {
    glide(*actor);
  }
  for (const auto& staged : cast_.stageFighters) {
    glide(*staged.second);
  }
  itemSpritesState_.flyingGlide.advance(seconds);
  techniqueEffectsState_.effectsSeconds =
      std::min(techniqueEffectsState_.effectsSeconds + seconds, BattleFrameSeconds);
  battleVisualsState_.visualsSeconds =
      std::min(battleVisualsState_.visualsSeconds + seconds, BattleFrameSeconds);
}

bool FieldFighters::letGo(FieldActor& actor) {
  if (!actor.fighter) {
    return false;
  }
  actor.fighter.reset();
  actor.fighterSlot.reset();
  actor.fighterGlide = {};
  actor.clipTween = {};
  actor.motion.reset();
  scene::beginTick(core_.world.registry().get<scene::Transform>(actor.entity));
  return true;
}

void FieldFighters::letGoRanOff(FieldActor& actor, std::optional<std::int32_t> npc) {
  if (!letGo(actor)) {
    return;
  }
  const std::optional<game::field::PlayerId> owner =
      !npc        ? cast_.battlePartner
      : *npc < -1 ? std::optional{static_cast<game::field::PlayerId>(-2 - *npc)}
                  : std::nullopt;
  const auto body = owner ? cast_.coopBodies.find(*owner) : cast_.coopBodies.end();
  if (body != cast_.coopBodies.end() && body->second.partner.actor.get() == &actor) {
    body->second.partner.shown = body->second.fieldBody && body->second.shown;
  }
  core::logInfo("field: a fighter ran off the battle (slot {}); the field takes it back",
                npc.value_or(-1));
}

} // namespace dwe::app
