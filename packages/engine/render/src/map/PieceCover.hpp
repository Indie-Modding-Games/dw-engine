#pragma once

#include <AssetsImage.hpp>
#include <CoreMath.hpp>
#include <MapCamera.hpp>

#include <cstdint>
#include <vector>

namespace dwe::render {

// How much a piece at rest hides of what is behind it, by squares of its box.
class PieceCover {
public:
  static constexpr float Square = 8.0F;

  // Hides nothing.
  PieceCover() = default;
  // `box` is where the piece is, in background pixels, and `part` where that is in its sheet, 0 to
  // 1.
  PieceCover(const PixelRect& box, const assets::Image& sheet, const PixelRect& part);

  [[nodiscard]] const PixelRect& box() const { return box_; }
  // How much of `area` it hides, 0 to 1.
  [[nodiscard]] float over(const PixelRect& area) const;

private:
  PixelRect box_;
  glm::uvec2 squares_{0};
  std::vector<float> hidden_;
};

} // namespace dwe::render
