#include <StoryItem.hpp>

#include <utility>

namespace dwe::session {

core::Result<StoryItem> storyItemOperand(const script::ApiCall& call, std::size_t index) {
  if (const auto id = call.text(index)) {
    return StoryItem{std::string{*id}};
  }
  const auto number = call.integer(index);
  if (!number) {
    return std::unexpected{number.error()};
  }
  return StoryItem{*number};
}

const assets::ItemEntry* findStoryItem(const assets::ItemTable& items, const StoryItem& item) {
  if (const auto* id = std::get_if<std::string>(&item)) {
    return items.find(*id);
  }
  const std::int64_t number = std::get<std::int64_t>(item);
  return std::in_range<std::int32_t>(number)
             ? items.findByOriginalIndex(static_cast<std::int32_t>(number))
             : nullptr;
}

std::string storyItemName(const StoryItem& item) {
  if (const auto* id = std::get_if<std::string>(&item)) {
    return *id;
  }
  return std::to_string(std::get<std::int64_t>(item));
}

} // namespace dwe::session
