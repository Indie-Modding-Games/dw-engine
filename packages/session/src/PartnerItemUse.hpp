#pragma once

#include <CoreError.hpp>
#include <InventoryUse.hpp>
#include <ItemEffect.hpp>
#include <ItemTable.hpp>

#include <cstdint>
#include <optional>
#include <utility>

namespace dwe::session {

class EvolutionAdapter;
class GameSession;
class InventoryBag;
class ItemCatalog;

// Giving the partner an item of the bag in the field: it may refuse it, and takes its effect; what
// the effect asks of the field's scene and the story waits here until they take it.
class PartnerItemUse {
public:
  // The bag and the catalog must outlive it; without `evolution` the evolution items do nothing.
  PartnerItemUse(InventoryBag* bag, const ItemCatalog* catalog, EvolutionAdapter* evolution);

  // Uses one of an item on the partner in the field: it may refuse it; an item used that is a key
  // item asks for the KeyItem autosave.
  core::Result<game::inventory::UseResult> use(GameSession& session, assets::ItemHandle item);
  // The two halves of `use` for the field's feeding scene: offer checks the item and lets the
  // partner refuse it (Accepted or why not), give consumes and applies it once the partner ate it.
  core::Result<game::inventory::UseResult> offer(GameSession& session, assets::ItemHandle item);
  core::Result<game::inventory::UseResult> give(GameSession& session, assets::ItemHandle item);
  // The healing particles the last item used in the field asks for (particle.c:
  // addHealingParticleEffect), once: the field's scene draws them.
  [[nodiscard]] std::optional<game::inventory::HealingParticles> takeHealingParticles() {
    return std::exchange(pendingHealing_, std::nullopt);
  }
  // The MAPHEAD section the last item used in the field asks the story for (item.c: handleChips,
  // the auto pilot chip), once: the game asks the story, which drops it while a script runs.
  [[nodiscard]] std::optional<std::int32_t> takeScriptSection() {
    return std::exchange(pendingSection_, std::nullopt);
  }

private:
  class PartnerTarget;

  InventoryBag* bag_;
  const ItemCatalog* catalog_;
  EvolutionAdapter* evolution_;
  std::optional<game::inventory::HealingParticles> pendingHealing_;
  std::optional<std::int32_t> pendingSection_;
};

} // namespace dwe::session
