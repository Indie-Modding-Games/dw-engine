#pragma once

#include <dwe/core/error.hpp>

#include <optional>
#include <string>

#include "field/scene/FieldCore.hpp"

namespace dwe::app {

struct FieldCore;
class MapEntry;

class MapPreviewer {
public:
  MapPreviewer(FieldCore& core, MapEntry& mapEntry) : core_(core), mapEntry_(mapEntry) {}
  // Refused when `mapId` is not the map shown, while a map change is under way, or for a patch
  // that is wrong or does not apply (the error names the patch's file and line). True when the
  // map was entered again, false when the collision was swapped in place. On an error the last
  // preview stays.
  core::Result<bool> previewMap(const std::string& mapId, assets::MapPatchText patch);
  // Drops the preview, giving the map shown back as the packs give it (in place, or entered again
  // where everyone stands). False when there was no preview.
  core::Result<bool> clearPreview();
  [[nodiscard]] const std::optional<MapPreview>& preview() const { return core_.shown.preview; }

private:
  // Shows `next` (in place, or entering the map again), keeping the last preview on an error.
  core::Result<void> showPreview(const std::string& mapId, std::optional<MapPreview> next,
                                 bool inPlace);

  FieldCore& core_;
  MapEntry& mapEntry_;
};

} // namespace dwe::app
