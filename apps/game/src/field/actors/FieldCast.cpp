#include "field/actors/FieldCast.hpp"

#include <Field.hpp>
#include <SceneWorld.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>

#include "field/actors/FieldActor.hpp"
#include "field/coop/CoopBody.hpp"
#include "field/scene/FieldCore.hpp"

namespace dwe::app {

FieldActor* FieldCast::fighterActor(std::optional<std::int32_t> npc) const {
  if (!npc) {
    return battlePartnerActor();
  }
  if (*npc < -1 && *npc >= allyFighterSlot(game::field::PlayerId{0xFF})) {
    const auto owner = static_cast<game::field::PlayerId>(-2 - *npc);
    if (const CoopPartner* remote = coopPartnerOf(owner); remote != nullptr && remote->actor) {
      return remote->actor.get();
    }
    return partnerActor.get();
  }
  if (const auto staged = std::ranges::find(
          stageFighters, *npc, &std::pair<std::int32_t, std::unique_ptr<FieldActor>>::first);
      staged != stageFighters.end()) {
    return staged->second.get();
  }
  const std::optional<scene::Entity> entity =
      *npc >= 0 ? core.field->npcs().roster().entityAt(static_cast<std::size_t>(*npc))
                : std::nullopt;
  if (!entity) {
    return nullptr;
  }
  const auto found = std::ranges::find(npcActors, *entity, &FieldActor::entity);
  return found != npcActors.end() ? found->get() : nullptr;
}

const FieldActor* FieldCast::actorOfEntity(scene::Entity entity) const {
  if (entity == playerActor->entity) {
    return playerActor.get();
  }
  if (entity == partnerActor->entity) {
    return partnerActor.get();
  }
  if (const auto npc = std::ranges::find(npcActors, entity, &FieldActor::entity);
      npc != npcActors.end()) {
    return npc->get();
  }
  return nullptr;
}

FieldActor* FieldCast::battlePartnerActor() const {
  if (battlePartner) {
    if (const CoopPartner* remote = coopPartnerOf(*battlePartner);
        remote != nullptr && remote->actor) {
      return remote->actor.get();
    }
  }
  return partnerActor.get();
}

CoopPartner* FieldCast::coopPartnerOf(game::field::PlayerId id) {
  const auto found = coopBodies.find(id);
  return found != coopBodies.end() ? &found->second.partner : nullptr;
}

const CoopPartner* FieldCast::coopPartnerOf(game::field::PlayerId id) const {
  const auto found = coopBodies.find(id);
  return found != coopBodies.end() ? &found->second.partner : nullptr;
}

} // namespace dwe::app
