#include "field/map/MapPreviewer.hpp"

#include <AssetsMapPatch.hpp>
#include <CoreError.hpp>
#include <CoreLog.hpp>

#include <expected>
#include <format>
#include <optional>
#include <string>
#include <utility>

#include "field/map/MapEntry.hpp"
#include "field/scene/FieldCore.hpp"

namespace dwe::app {

core::Result<bool> MapPreviewer::previewMap(const std::string& mapId, assets::MapPatchText patch) {
  const std::string shown = core_.field->terrain().mapId();
  if (shown.empty()) {
    return core::fail("no map is shown");
  }
  if (mapId != shown) {
    return core::fail(std::format("the game shows {}, not {}", shown, mapId));
  }
  if (core_.field->transition().mapChangePending()) {
    return core::fail("a map change is under way");
  }
  auto sections = assets::mapPatchSections(patch.text);
  if (!sections) {
    return core::fail(std::format("patch {}: {}", patch.file, sections.error().message));
  }
  const bool onlyCollision = sections->onlyCollision();
  const bool inPlace =
      onlyCollision && (!core_.shown.preview || core_.shown.preview->onlyCollision);
  if (auto shownNow = showPreview(
          mapId,
          MapPreview{.map = mapId, .patch = std::move(patch), .onlyCollision = onlyCollision},
          inPlace);
      !shownNow) {
    return std::unexpected{shownNow.error()};
  }
  core::logInfo("field: previewing a patch of {}{}", mapId,
                inPlace ? ", its collision swapped in place" : ", entered again");
  return !inPlace;
}

core::Result<bool> MapPreviewer::clearPreview() {
  if (!core_.shown.preview) {
    return false;
  }
  const std::string mapId = core_.field->terrain().mapId();
  if (mapId != core_.shown.preview->map) {
    core_.shown.preview.reset();
    return true;
  }
  if (core_.field->transition().mapChangePending()) {
    return core::fail("a map change is under way");
  }
  if (auto shownNow = showPreview(mapId, std::nullopt, core_.shown.preview->onlyCollision);
      !shownNow) {
    return std::unexpected{shownNow.error()};
  }
  core::logInfo("field: the preview of {} cleared", mapId);
  return true;
}

core::Result<void> MapPreviewer::showPreview(const std::string& mapId,
                                             std::optional<MapPreview> next, bool inPlace) {
  std::optional<MapPreview> previous = std::exchange(core_.shown.preview, std::move(next));
  auto applied = inPlace ? mapEntry_.swapCollision(mapId) : mapEntry_.enterWhereTheyStand(mapId);
  if (!applied) {
    core_.shown.preview = std::move(previous);
    return std::unexpected{applied.error()};
  }
  return {};
}

} // namespace dwe::app
