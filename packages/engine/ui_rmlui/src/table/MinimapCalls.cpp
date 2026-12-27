#include "table/MinimapCalls.hpp"

#include <algorithm>
#include <cstring>
#include <span>
#include <vector>

#include "table/RmlUiTable.hpp"

namespace dwe::ui::rmlui_table {

MinimapPicture minimapPictureOf(const dwe_ui_minimap_picture* picture) {
  MinimapPicture made;
  if (picture != nullptr && picture->rgba != nullptr) {
    made.image = assets::Image{.width = picture->width, .height = picture->height, .pixels = {}};
    made.image.pixels.resize(std::size_t{picture->width} * picture->height * 4U);
    std::memcpy(made.image.pixels.data(), picture->rgba, made.image.pixels.size());
    std::ranges::copy(picture->from_grid, made.fromGrid.begin());
  }
  return made;
}

namespace {

std::vector<MinimapMark> marksOf(const dwe_ui_minimap_mark* marks, std::uint32_t count) {
  std::vector<MinimapMark> made;
  for (const dwe_ui_minimap_mark& mark : std::span{marks, marks == nullptr ? 0U : count}) {
    if (mark.kind <= DWE_UI_MARK_DOOR) {
      made.push_back({.x = mark.x,
                      .z = mark.z,
                      .kind = static_cast<MinimapMarkKind>(mark.kind),
                      .pinned = mark.pinned != 0});
    }
  }
  return made;
}

} // namespace

void minimapMarks(dwe_ui_backend* backend, const dwe_ui_minimap_mark* marks, std::uint32_t count) {
  self(backend).backend().hudFeed().setMinimapMarks(marksOf(marks, count));
}

} // namespace dwe::ui::rmlui_table
