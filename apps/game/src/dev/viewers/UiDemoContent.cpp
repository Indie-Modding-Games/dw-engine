#include "UiDemoContent.hpp"

#include <dwe/assets/content_id.hpp>
#include <dwe/assets/map_table.hpp>
#include <dwe/content/team_packs.hpp>
#include <dwe/core/log.hpp>
#include <dwe/localization/catalog.hpp>

#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::app {

namespace {

// A small walled area with a pillar, for running the demo without extracted content.
assets::MapDocument testMap() {
  assets::MapDocument map;
  map.id = "test";
  constexpr int Size = assets::MapCollision::Size;
  constexpr int First = 38;
  constexpr int Last = 62;
  constexpr int PillarFirst = 47;
  constexpr int PillarLast = 52;
  for (int row = 0; row < Size; ++row) {
    for (int column = 0; column < Size; ++column) {
      const bool inside = column >= First && column <= Last && row >= First && row <= Last;
      const bool pillar =
          column >= PillarFirst && column <= PillarLast && row >= PillarFirst && row <= PillarLast;
      if (!inside || pillar) {
        map.collision.setValue({.column = column, .row = row}, assets::MapCollision::BlockedBit);
      }
    }
  }
  return map;
}

// The key of the test map's name among the texts.
constexpr std::string_view TestMapNameKey = "dev.test_map";

struct MapNames {
  std::string name;
  std::string nameKey;
};

std::optional<MapNames> mapNamesOf(const assets::VirtualFileSystem& files, const std::string& id) {
  auto table = assets::loadMapTable(files);
  if (!table) {
    return std::nullopt;
  }
  const assets::MapEntry* entry = table->find(id);
  if (entry == nullptr) {
    return std::nullopt;
  }
  const std::string_view shown = table->displayName(*entry);
  if (shown.empty()) {
    return std::nullopt;
  }
  const auto added = assets::ContentId::parse(id);
  return MapNames{.name = std::string{shown},
                  .nameKey = added && added->isNamespaced()
                                 ? localization::addedMapNameKey(*added)
                                 : localization::mapNameKey(entry->loadingName)};
}

} // namespace

core::Result<MountedContent> mountContent(const assets::FileSystem& disk,
                                          const std::filesystem::path& content) {
  std::vector<assets::FoundPack> found;
  for (const std::filesystem::path& folder : {content, dwe::content::teamPacksFolder()}) {
    auto packs = assets::findPacks(disk, folder);
    if (!packs) {
      return std::unexpected{packs.error()};
    }
    found.insert(found.end(), packs->packs.begin(), packs->packs.end());
  }
  // The content folder and the team's packs are the engine's own.
  auto opened = assets::openPacks(disk, found, assets::PackOrigin::Engine);
  if (!opened) {
    return std::unexpected{opened.error()};
  }
  auto files = assets::VirtualFileSystem::mount(opened->locations);
  if (!files) {
    return std::unexpected{files.error()};
  }
  return MountedContent{.opened = std::move(*opened), .files = std::move(*files)};
}

LoadedMap loadDemoMap(const assets::VirtualFileSystem* files, const std::string& id) {
  if (files != nullptr) {
    auto map = assets::loadMapDocument(*files, id);
    if (map) {
      MapNames names = mapNamesOf(*files, id).value_or(MapNames{.name = id, .nameKey = {}});
      return {.document = std::move(*map),
              .name = std::move(names.name),
              .nameKey = std::move(names.nameKey)};
    }
    core::logWarning("ui demo: map {}: {}; showing a test map", id, map.error().message);
  }
  return {.document = testMap(),
          .name = std::string{TestMapNameKey},
          .nameKey = std::string{TestMapNameKey}};
}

} // namespace dwe::app
