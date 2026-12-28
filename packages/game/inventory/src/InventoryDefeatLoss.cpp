#include <InventoryDefeatLoss.hpp>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>

namespace dwe::game::inventory {

namespace {

constexpr std::int32_t LossFullPercent = 100;

std::vector<std::size_t> losableSlots(const Inventory& inventory, const assets::ItemTable& items) {
  const InventoryRules& rules = inventory.rules();
  std::vector<std::size_t> losable;
  for (std::size_t i = 0; i < inventory.slots().size(); ++i) {
    const std::optional<Stack>& slot = inventory.slots()[i];
    if (slot && !(rules.defeatKeepsKeyItems && isKeyItem(items.at(slot->item), rules.use))) {
      losable.push_back(i);
    }
  }
  return losable;
}

std::int32_t defeatLossCount(const Inventory& inventory, const assets::ItemTable& items) {
  return static_cast<std::int32_t>(losableSlots(inventory, items).size()) *
         inventory.rules().defeatLostPercent / LossFullPercent;
}

std::optional<Stack> pickLosableStack(const Inventory& inventory, const assets::ItemTable& items,
                                      ruleset::Random& random) {
  const std::vector<std::size_t> losable = losableSlots(inventory, items);
  if (losable.empty()) {
    return std::nullopt;
  }
  const auto pick =
      static_cast<std::size_t>(random.below(static_cast<std::int32_t>(losable.size())));
  return inventory.slots()[losable[pick]];
}

} // namespace

// script_common.c: handleItemLoss. Once the bag is empty the original's remaining picks find an
// empty slot and change nothing (item.c: removeItem ignores it), so stopping there loses the same.
std::vector<Stack> loseOnDefeat(Inventory& inventory, const assets::ItemTable& items,
                                ruleset::Random& random) {
  const std::int32_t losses = defeatLossCount(inventory, items);
  std::vector<Stack> lost;
  for (std::int32_t loss = 0; loss < losses; ++loss) {
    const std::optional<Stack> picked = pickLosableStack(inventory, items, random);
    if (!picked) {
      break;
    }
    lost.push_back(*picked);
    inventory.remove(picked->item, std::numeric_limits<std::int32_t>::max());
  }
  return lost;
}

} // namespace dwe::game::inventory
