#include "validation/WarpChecker.hpp"

#include <AssetsMapPatch.hpp>
#include <AssetsMapWarps.hpp>
#include <FileSystem.hpp>
#include <MapDocument.hpp>

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <span>
#include <system_error>
#include <utility>

#include "validation/BytesText.hpp"

namespace dwe::dwx::validation {

namespace {

using core::YamlNode;

// The keys of a map's warps and of an exit's number there.
constexpr std::string_view WarpsKey = "warps";
constexpr std::string_view WarpExitKey = "exit";

bool isExitNumber(const YamlNode& item, std::int32_t exit) {
  const YamlNode* number = item.isMapping() ? item.find(WarpExitKey) : nullptr;
  if (number == nullptr || !number->isScalar()) {
    return false;
  }
  const std::string& text = number->text();
  std::int32_t value = 0;
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
  return error == std::errc{} && end == text.data() + text.size() && value == exit;
}

// The line (from 1) of an exit's item in the warps of a map's data or patch, as the parser read it,
// or 0 when there is none.
std::size_t warpLine(const YamlNode& document, std::int32_t exit) {
  const YamlNode* warps = document.isMapping() ? document.find(WarpsKey) : nullptr;
  if (warps == nullptr || !warps->isSequence()) {
    return 0;
  }
  const auto item = std::ranges::find_if(
      warps->items(), [&](const YamlNode& entry) { return isExitNumber(entry, exit); });
  return item == warps->items().end() ? 0 : item->line();
}

} // namespace

void WarpChecker::check(const assets::AssetId& id, const std::string& file,
                        const YamlNode& document) {
  const assets::MapTable* maps = mapTable();
  const std::optional<std::string> mapId = assets::mapIdOfAsset(id);
  if (maps == nullptr || !mapId) {
    return;
  }
  auto map = assets::loadMapDocument(*stack_, *mapId);
  if (!map) {
    return;
  }
  const bool basePack = assets::isBaseMapData(*stack_, *mapId);
  for (const assets::WarpIssue& issue : assets::resolveWarpTargets(*map, *maps, basePack)) {
    std::string message = assets::warpIssueMessage(*mapId, issue);
    if (const assets::MapExitPatch* patch = map->exitPatch(issue.exit)) {
      addPatchProblem(*mapId, patch->pack, issue.exit, std::move(message));
    } else {
      log_->add(file, warpLine(document, issue.exit), 0, std::move(message));
    }
  }
}

void WarpChecker::addPatchProblem(std::string_view mapId, std::string_view pack, std::int32_t exit,
                                  std::string message) {
  const auto patchId = assets::mapPatchId(mapId);
  const std::span<const assets::AssetSource> sources =
      patchId ? stack_->sources(*patchId) : std::span<const assets::AssetSource>{};
  const auto source = std::ranges::find(sources, pack, &assets::AssetSource::packId);
  if (source == sources.end()) {
    return;
  }
  std::size_t line = 0;
  if (const auto bytes = stack_->read(*source)) {
    if (const auto patch = core::parseYaml(textOf(*bytes))) {
      line = warpLine(*patch, exit);
    }
  }
  log_->add(assets::pathText(source->file), line, 0, std::move(message));
}

const assets::MapTable* WarpChecker::mapTable() {
  if (!mapTableRead_) {
    mapTableRead_ = true;
    if (auto table = assets::loadMapTable(*stack_)) {
      mapTable_ = std::move(*table);
    }
  }
  return mapTable_ ? &*mapTable_ : nullptr;
}

} // namespace dwe::dwx::validation
