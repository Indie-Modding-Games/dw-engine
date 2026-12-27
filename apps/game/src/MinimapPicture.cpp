#include "MinimapPicture.hpp"

#include <CoreMath.hpp>
#include <MapCamera.hpp>
#include <MapViewpoint.hpp>

#include <cstddef>

namespace dwe::app {

ui::MinimapPicture minimapPictureOf(const assets::Image& picture, const assets::MapDocument& map,
                                    const ui::MinimapGrid& grid) {
  if (picture.width == 0 || picture.height == 0) {
    return {};
  }
  const render::MapCameraDesc camera = render::mapCameraDesc(map);
  const glm::mat3 toWorld{
      {grid.cellSize, 0.0F, 0.0F}, {0.0F, grid.cellSize, 0.0F}, {grid.originX, grid.originZ, 1.0F}};
  const glm::mat3 toShare{{1.0F / camera.backgroundSize.x, 0.0F, 0.0F},
                          {0.0F, 1.0F / camera.backgroundSize.y, 0.0F},
                          {0.0F, 0.0F, 1.0F}};
  const glm::mat3 toPicture = toShare * render::MapViewpoint{camera}.groundToBackground() * toWorld;
  ui::MinimapPicture made{.image = picture};
  for (std::size_t row = 0; row < 3; ++row) {
    for (std::size_t column = 0; column < 3; ++column) {
      made.fromGrid.at((row * 3) + column) =
          toPicture[static_cast<glm::length_t>(column)][static_cast<glm::length_t>(row)];
    }
  }
  return made;
}

} // namespace dwe::app
