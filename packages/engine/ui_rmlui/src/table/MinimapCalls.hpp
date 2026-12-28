#pragma once

#include <UiMinimap.hpp>

#include <dwe_ui_backend.h>

#include <cstddef>
#include <cstdint>

namespace dwe::ui::rmlui_table {

// The picture a grid of either table carries; empty when its host is older than the field.
[[nodiscard]] MinimapPicture minimapPictureOf(const dwe_ui_minimap_picture* picture);

template <typename Grid>
[[nodiscard]] MinimapPicture minimapPictureOf(const Grid& grid) {
  return minimapPictureOf(grid.size > offsetof(Grid, picture) ? grid.picture : nullptr);
}

void minimapMarks(dwe_ui_backend* backend, const dwe_ui_minimap_mark* marks, std::uint32_t count);

} // namespace dwe::ui::rmlui_table
