#include <InventoryDefeatLoss.hpp>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>

namespace dwe::game::inventory {

namespace {

constexpr std::int32_t LossFullPercent = 100;

std::vector<std::size_t> occupiedSlots(const Inventory& inventory) {
  std::vector<std::size_t> occupied;
  for (std::size_t i = 0; i < inventory.slots().size(); ++i) {
    if (inventory.slots()[i]) {
      occupied.push_back(i);
    }
  }
  return occupied;
}

std::int32_t defeatLossCount(const Inventory& inventory) {
  return static_cast<std::int32_t>(occupiedSlots(inventory).size()) *
         inventory.rules().defeatLostPercent / LossFullPercent;
}

std::optional<Stack> pickOccupiedStack(const Inventory& inventory, ruleset::Random& random) {
  const std::vector<std::size_t> occupied = occupiedSlots(inventory);
  if (occupied.empty()) {
    return std::nullopt;
  }
  const auto pick =
      static_cast<std::size_t>(random.below(static_cast<std::int32_t>(occupied.size())));
  return inventory.slots()[occupied[pick]];
}

} // namespace

// script_common.c: handleItemLoss. Once the bag is empty the original's remaining picks find an
// empty slot and change nothing (item.c: removeItem ignores it), so stopping there loses the same.
std::vector<Stack> loseOnDefeat(Inventory& inventory, ruleset::Random& random) {
  const std::int32_t losses = defeatLossCount(inventory);
  std::vector<Stack> lost;
  for (std::int32_t loss = 0; loss < losses; ++loss) {
    const std::optional<Stack> picked = pickOccupiedStack(inventory, random);
    if (!picked) {
      break;
    }
    lost.push_back(*picked);
    inventory.remove(picked->item, std::numeric_limits<std::int32_t>::max());
  }
  return lost;
}

} // namespace dwe::game::inventory
