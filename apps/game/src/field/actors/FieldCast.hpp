#pragma once

#include <dwe/game/field/field.hpp>
#include <dwe/scene/world.hpp>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "field/actors/FieldActor.hpp"
#include "field/coop/CoopBody.hpp"

namespace dwe::app {

struct FieldCore;

struct FieldCast {

  explicit FieldCast(FieldCore& core) : core(core) {}
  [[nodiscard]] FieldActor* fighterActor(std::optional<std::int32_t> npc) const;
  // The player's, the partner's or a map NPC's actor, or none.
  [[nodiscard]] const FieldActor* actorOfEntity(scene::Entity entity) const;
  // The actor the battle's partner is drawn on (setBattlePartner), the own partner when the chosen
  // one is not there.
  [[nodiscard]] FieldActor* battlePartnerActor() const;
  // The partner drawn for co-op player `id`, if this scene has that player.
  [[nodiscard]] CoopPartner* coopPartnerOf(game::field::PlayerId id);
  [[nodiscard]] const CoopPartner* coopPartnerOf(game::field::PlayerId id) const;
  FieldCore& core;
  std::unique_ptr<FieldActor> playerActor;
  std::unique_ptr<FieldActor> partnerActor;
  std::vector<std::unique_ptr<FieldActor>> npcActors;
  // addStageFighter's, by id.
  std::vector<std::pair<std::int32_t, std::unique_ptr<FieldActor>>> stageFighters;
  std::map<game::field::PlayerId, CoopBody> coopBodies;
  std::optional<game::field::PlayerId> battlePartner;
  // The NPCs whose model could not be loaded, logged once each.
  std::vector<scene::Entity> npcsNotShown;
  std::vector<scene::Entity> hiddenNpcs;
};

} // namespace dwe::app
