#include <ContentId.hpp>
#include <CoreLog.hpp>
#include <StoryAddedMaps.hpp>
#include <VirtualFileSystem.hpp>

#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <string_view>
#include <utility>

namespace dwe::session {

template <class Find>
const assets::MapEntry* AddedMapStories::find(Find find) {
  bool fresh = false;
  while (true) {
    if (table_) {
      if (const assets::MapEntry* entry = find(*table_)) {
        return entry;
      }
    }
    if (std::exchange(fresh, true)) {
      return nullptr;
    }
    auto read = assets::loadMapTable(*files_);
    if (!read) {
      core::logDebug("story: no map table for the added maps: {}", read.error().message);
      table_.reset();
      return nullptr;
    }
    table_ = std::move(*read);
  }
}

std::optional<AddedMapStory> AddedMapStories::storyOf(const assets::MapEntry* entry) const {
  constexpr std::int32_t Highest = std::numeric_limits<std::uint16_t>::max() - AddedMapScripts;
  if (entry == nullptr || entry->originalIndex || entry->index < 0 || entry->index > Highest) {
    return std::nullopt;
  }
  auto module = assets::AssetId::parse(
      std::format("map/{}/{}", assets::contentAssetPath(entry->id), MapStoryLeaf));
  if (!module) {
    return std::nullopt;
  }
  return AddedMapStory{.map = entry->id,
                       .number = entry->index,
                       .script = static_cast<std::uint16_t>(AddedMapScripts + entry->index),
                       .module = *module};
}

std::optional<AddedMapStory> AddedMapStories::byNumber(std::int32_t number) {
  return storyOf(
      find([number](const assets::MapTable& table) { return table.findByIndex(number); }));
}

std::optional<AddedMapStory> AddedMapStories::byScript(std::uint16_t script) {
  if (script < AddedMapScripts) {
    return std::nullopt;
  }
  return byNumber(script - AddedMapScripts);
}

std::optional<std::int32_t> AddedMapStories::numberOf(std::string_view id) {
  const assets::MapEntry* entry =
      find([id](const assets::MapTable& table) { return table.find(id); });
  return entry != nullptr ? std::optional{entry->index} : std::nullopt;
}

} // namespace dwe::session
