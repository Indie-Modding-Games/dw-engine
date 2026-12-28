#include <map/PieceCover.hpp>

#include <algorithm>
#include <cstddef>

namespace dwe::render {

namespace {

float sharedArea(const PixelRect& one, const PixelRect& other) {
  const glm::vec2 from = glm::max(one.origin, other.origin);
  const glm::vec2 to = glm::min(one.origin + one.size, other.origin + other.size);
  const glm::vec2 size = glm::max(to - from, glm::vec2{0.0F});
  return size.x * size.y;
}

float alphaAt(const assets::Image& sheet, glm::vec2 uv) {
  const glm::vec2 size{sheet.width, sheet.height};
  const glm::uvec2 texel{glm::clamp(uv * size, glm::vec2{0.0F}, size - 1.0F)};
  const std::size_t pixel = (std::size_t{texel.y} * sheet.width) + texel.x;
  return static_cast<float>(std::to_integer<std::uint8_t>(sheet.pixels[(pixel * 4) + 3])) / 255.0F;
}

// The mean of a few pixels of a part of the sheet.
float meanAlpha(const assets::Image& sheet, const PixelRect& part) {
  constexpr std::uint32_t Side = 4;
  float sum = 0.0F;
  for (std::uint32_t y = 0; y < Side; ++y) {
    for (std::uint32_t x = 0; x < Side; ++x) {
      const glm::vec2 at = (glm::vec2{x, y} + 0.5F) / static_cast<float>(Side);
      sum += alphaAt(sheet, part.origin + (at * part.size));
    }
  }
  return sum / static_cast<float>(Side * Side);
}

} // namespace

PieceCover::PieceCover(const PixelRect& box, const assets::Image& sheet, const PixelRect& part)
    : box_{box}, squares_{glm::max(glm::ceil(box.size / Square), 1.0F)} {
  if (sheet.pixels.empty()) {
    squares_ = glm::uvec2{0};
    return;
  }
  const glm::vec2 step = part.size * (Square / box.size);
  hidden_.reserve(std::size_t{squares_.x} * squares_.y);
  for (std::uint32_t row = 0; row < squares_.y; ++row) {
    for (std::uint32_t column = 0; column < squares_.x; ++column) {
      const glm::vec2 from = glm::vec2{column, row} * step;
      hidden_.push_back(meanAlpha(
          sheet, {.origin = part.origin + from, .size = glm::min(step, part.size - from)}));
    }
  }
}

float PieceCover::over(const PixelRect& area) const {
  const float whole = area.size.x * area.size.y;
  if (whole <= 0.0F || squares_.x == 0 || sharedArea(box_, area) <= 0.0F) {
    return 0.0F;
  }
  const glm::uvec2 first{glm::max((area.origin - box_.origin) / Square, 0.0F)};
  const glm::uvec2 last =
      glm::min(glm::uvec2{glm::ceil((area.origin + area.size - box_.origin) / Square)}, squares_);
  float hidden = 0.0F;
  for (std::uint32_t row = first.y; row < last.y; ++row) {
    for (std::uint32_t column = first.x; column < last.x; ++column) {
      const PixelRect square{.origin = box_.origin + (glm::vec2{column, row} * Square),
                             .size = glm::vec2{Square}};
      hidden += sharedArea(square, area) * hidden_[(std::size_t{row} * squares_.x) + column];
    }
  }
  return std::min(hidden / whole, 1.0F);
}

} // namespace dwe::render
