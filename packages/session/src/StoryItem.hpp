#pragma once

#include <ApiRegistry.hpp>
#include <CoreError.hpp>
#include <ItemTable.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <variant>

namespace dwe::session {

// An item a story order names: the original's number, or an item's id (any item, a pack's too).
using StoryItem = std::variant<std::int64_t, std::string>;

// Operand `index` of a call as an item: a text is an item's id, an integer the original's number.
core::Result<StoryItem> storyItemOperand(const script::ApiCall& call, std::size_t index);

// The item's entry in `items`, or nullptr.
const assets::ItemEntry* findStoryItem(const assets::ItemTable& items, const StoryItem& item);

// The number or the id, for a message.
std::string storyItemName(const StoryItem& item);

} // namespace dwe::session
