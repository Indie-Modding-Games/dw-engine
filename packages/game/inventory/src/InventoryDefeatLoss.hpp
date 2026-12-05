#pragma once

#include <Inventory.hpp>
#include <RulesetRandom.hpp>

#include <vector>

namespace dwe::game::inventory {

// A defeat's loss (script_common.c: handleItemLoss): defeat.lost_percent of the occupied slots,
// rounded down and counted once before any loss, are picks of a random occupied slot; each pick
// takes every stack of that slot's item. Returns the picked stacks, which the recycle shop counts;
// the item's other stacks are lost with them. Stops early if the bag empties.
std::vector<Stack> loseOnDefeat(Inventory& inventory, ruleset::Random& random);

} // namespace dwe::game::inventory
