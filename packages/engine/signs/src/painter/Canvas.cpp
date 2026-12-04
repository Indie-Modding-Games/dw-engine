#include "Canvas.hpp"

#include <algorithm>
#include <cmath>

namespace dwe::signs::painter {

Color colorOf(const assets::PaletteColor& color) {
  return {.red = static_cast<float>(color.red),
          .green = static_cast<float>(color.green),
          .blue = static_cast<float>(color.blue)};
}

Color mix(const Color& from, const Color& to, float amount) {
  return {.red = std::lerp(from.red, to.red, amount),
          .green = std::lerp(from.green, to.green, amount),
          .blue = std::lerp(from.blue, to.blue, amount)};
}

Color operator+(const Color& lhs, const Color& rhs) {
  return {.red = lhs.red + rhs.red, .green = lhs.green + rhs.green, .blue = lhs.blue + rhs.blue};
}

Color operator*(const Color& color, float factor) {
  return {.red = color.red * factor, .green = color.green * factor, .blue = color.blue * factor};
}

Color operator/(const Color& color, float divisor) {
  return {.red = color.red / divisor, .green = color.green / divisor, .blue = color.blue / divisor};
}

float distance(const Color& lhs, const Color& rhs) {
  const float red = lhs.red - rhs.red;
  const float green = lhs.green - rhs.green;
  const float blue = lhs.blue - rhs.blue;
  return std::sqrt(((2.0F * red * red) + (4.0F * green * green) + (3.0F * blue * blue)) / 9.0F);
}

PixelRect intersect(const PixelRect& lhs, const PixelRect& rhs) {
  const std::int32_t left = std::max(lhs.x, rhs.x);
  const std::int32_t top = std::max(lhs.y, rhs.y);
  const std::int32_t right = std::min(lhs.x + lhs.width, rhs.x + rhs.width);
  const std::int32_t bottom = std::min(lhs.y + lhs.height, rhs.y + rhs.height);
  if (right <= left || bottom <= top) {
    return {};
  }
  return {.x = left, .y = top, .width = right - left, .height = bottom - top};
}

PixelRect unite(const PixelRect& lhs, const PixelRect& rhs) {
  if (lhs.width <= 0 || lhs.height <= 0) {
    return rhs;
  }
  if (rhs.width <= 0 || rhs.height <= 0) {
    return lhs;
  }
  const std::int32_t left = std::min(lhs.x, rhs.x);
  const std::int32_t top = std::min(lhs.y, rhs.y);
  return {.x = left,
          .y = top,
          .width = std::max(lhs.x + lhs.width, rhs.x + rhs.width) - left,
          .height = std::max(lhs.y + lhs.height, rhs.y + rhs.height) - top};
}

bool empty(const PixelRect& rect) {
  return rect.width <= 0 || rect.height <= 0;
}

PixelRect boundsOf(const assets::IndexedImage& image) {
  return {.x = 0,
          .y = 0,
          .width = static_cast<std::int32_t>(image.width),
          .height = static_cast<std::int32_t>(image.height)};
}

Canvas::Canvas(const assets::IndexedImage& image, std::span<const assets::PaletteColor> palette,
               PixelRect rect)
    : image_(&image), palette_(palette), rect_(rect),
      colors_(static_cast<std::size_t>(rect.width) * static_cast<std::size_t>(rect.height)),
      changed_(colors_.size(), false), clear_(colors_.size(), false) {
  forEachPixel(rect, [this](std::int32_t x, std::int32_t y) {
    colors_[slotIn(rect_, x, y)] = imageColor(x, y);
  });
}

Color Canvas::imageColor(std::int32_t x, std::int32_t y) const {
  const std::uint8_t index = indexAt(*image_, x, y);
  return index < palette_.size() ? colorOf(palette_[index]) : Color{};
}

void Canvas::set(std::int32_t x, std::int32_t y, const Color& color) {
  colors_[slotIn(rect_, x, y)] = color;
  changed_[slotIn(rect_, x, y)] = true;
}

void Canvas::makeClear(std::int32_t x, std::int32_t y) {
  clear_[slotIn(rect_, x, y)] = true;
  changed_[slotIn(rect_, x, y)] = true;
}

void Canvas::setOpaque(std::int32_t x, std::int32_t y, const Color& color) {
  set(x, y, color);
  clear_[slotIn(rect_, x, y)] = false;
}

void setSlots(Canvas& canvas, const PixelRect& rect, const SlotColors& colors) {
  for (const auto& [at, color] : colors) {
    canvas.set(rect.x + static_cast<std::int32_t>(at % static_cast<std::size_t>(rect.width)),
               rect.y + static_cast<std::int32_t>(at / static_cast<std::size_t>(rect.width)),
               color);
  }
}

} // namespace dwe::signs::painter
