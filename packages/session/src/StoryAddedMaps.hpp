#pragma once

#include <AssetId.hpp>
#include <MapTable.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::session {

// The story of the maps a pack adds (apps/docs/modding/new-maps.md#story): each one's module is
// `map/<pack>/<name>/story.lua`, its on_enter is the map-head section of the map's number and its
// sections those of the map's script, numbered AddedMapScripts + the map's number.
inline constexpr std::uint16_t AddedMapScripts = 0x8000;
inline constexpr std::string_view MapStoryLeaf = "story";

struct AddedMapStory {
  std::string map;
  std::int32_t number = 0;
  std::uint16_t script = 0;
  assets::AssetId module;
};

// The maps of data/maps as the story sees them: read the first time one is asked for, and once more
// when a map is not found (a map editor's new map after a reload).
class AddedMapStories {
public:
  explicit AddedMapStories(const assets::VirtualFileSystem& files) : files_{&files} {}

  // The added map with this number, or nothing for the original's.
  [[nodiscard]] std::optional<AddedMapStory> byNumber(std::int32_t number);
  // The added map whose script this is.
  [[nodiscard]] std::optional<AddedMapStory> byScript(std::uint16_t script);
  // The number of any map by its id: the original's index or the one the engine gave.
  [[nodiscard]] std::optional<std::int32_t> numberOf(std::string_view id);
  void clear() { table_.reset(); }

private:
  template <class Find>
  [[nodiscard]] const assets::MapEntry* find(Find find);
  [[nodiscard]] std::optional<AddedMapStory> storyOf(const assets::MapEntry* entry) const;

  const assets::VirtualFileSystem* files_;
  std::optional<assets::MapTable> table_;
};

} // namespace dwe::session
