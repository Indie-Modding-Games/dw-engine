#pragma once

#include <Inventory.hpp>

#include <cstdint>
#include <span>

namespace dwe::game::inventory {

// Whether a swap of items fits a bag (swapItems): it does, the bag holds fewer of an item than it
// gives, or it has no room for all it gets (a stack's limit or no free slot).
enum class SwapCheck : std::uint8_t { Ok, Missing, NoRoom };

// Gives `give` and takes `get` in one go (a co-op trade, an engine addition; the original has no
// trades between players): each item given comes out of its stacks first to last, exactly that
// many; each item got goes in by the stacking rule, none of it lost. All of it happens, or nothing
// when it does not fit (the answer). canSwap only says whether it would.
[[nodiscard]] SwapCheck canSwap(const Inventory& inventory, std::span<const Stack> give,
                                std::span<const Stack> get);
SwapCheck swapItems(Inventory& inventory, std::span<const Stack> give, std::span<const Stack> get);

} // namespace dwe::game::inventory
