#include "MapSpawnCheck.hpp"

#include <dwe/assets/content_id.hpp>
#include <dwe/assets/digimon_table.hpp>
#include <dwe/assets/map_document.hpp>
#include <dwe/assets/map_patch.hpp>

#include <algorithm>
#include <optional>
#include <set>
#include <string>
#include <string_view>

namespace dwe::app {
namespace {

constexpr std::string_view MapPrefix = "map/";
constexpr std::string_view DataSuffix = "/data";

// The map of a map's data or patch id, map/<id>/data or map/<id>/patch; a namespaced map's folder
// is map/<pack>/<name>/ (ContentId::assetPath).
std::optional<std::string> mapOf(std::string_view id) {
  if (!id.starts_with(MapPrefix)) {
    return std::nullopt;
  }
  id.remove_prefix(MapPrefix.size());
  const std::size_t slash = id.rfind('/');
  if (slash == std::string_view::npos) {
    return std::nullopt;
  }
  const std::string_view leaf = id.substr(slash + 1);
  if (leaf != DataSuffix.substr(1) && leaf != assets::MapPatchLeaf) {
    return std::nullopt;
  }
  std::string map{id.substr(0, slash)};
  std::ranges::replace(map, '/', assets::ContentNamespaceSeparator);
  return map;
}

bool fromMod(const assets::VirtualFileSystem& files, const assets::AssetId& id) {
  return std::ranges::any_of(files.sources(id), [&](const assets::AssetSource& source) {
    return files.packOf(source).origin == assets::PackOrigin::Mod;
  });
}

std::set<std::string, std::less<>> modMaps(const assets::VirtualFileSystem& files) {
  std::set<std::string, std::less<>> maps;
  for (const assets::AssetId& id : files.ids()) {
    if (const auto map = mapOf(id.str()); map && fromMod(files, id)) {
      maps.emplace(*map);
    }
  }
  return maps;
}

} // namespace

std::vector<SkippedSpawn> modSpawnsWithoutSpecies(const assets::VirtualFileSystem& files) {
  std::vector<SkippedSpawn> skipped;
  const auto table = assets::loadDigimonTable(files, *assets::AssetId::parse("data/digimon"));
  if (!table) {
    return skipped;
  }
  for (const std::string& map : modMaps(files)) {
    auto document = assets::loadMapDocument(files, map);
    if (!document) {
      continue;
    }
    for (std::size_t slot = 0; slot < document->npcs.size(); ++slot) {
      const auto& species = document->npcs[slot].digimon;
      if (species && table->find(*species) == nullptr) {
        skipped.push_back({.map = map, .slot = slot, .species = *species});
      }
    }
  }
  return skipped;
}

} // namespace dwe::app
