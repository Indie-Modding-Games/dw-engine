#pragma once

#include <dwe/assets/indexed_image.hpp>
#include <dwe/signs/sign_overlay.hpp>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

// The colours a sign paints with and the canvas it paints them on, before they are matched to the
// image's palette.
namespace dwe::signs::painter {

struct Color {
  float red = 0.0F;
  float green = 0.0F;
  float blue = 0.0F;
};

Color colorOf(const assets::PaletteColor& color);
Color mix(const Color& from, const Color& to, float amount);
Color operator+(const Color& lhs, const Color& rhs);
Color operator*(const Color& color, float factor);
Color operator/(const Color& color, float divisor);
// The eye-weighted distance between two colours, on the 0-255 scale of a channel.
float distance(const Color& lhs, const Color& rhs);

PixelRect intersect(const PixelRect& lhs, const PixelRect& rhs);
PixelRect unite(const PixelRect& lhs, const PixelRect& rhs);
bool empty(const PixelRect& rect);
PixelRect boundsOf(const assets::IndexedImage& image);

// Runs visit(x, y) on each pixel of the rectangle, row by row.
// The first pixel of the rectangle, row by row, where test(x, y) holds.
template <typename Test>
std::optional<std::pair<std::int32_t, std::int32_t>> findPixel(const PixelRect& rect, Test&& test) {
  for (std::int32_t y = rect.y; y < rect.y + rect.height; ++y) {
    for (std::int32_t x = rect.x; x < rect.x + rect.width; ++x) {
      if (test(x, y)) {
        return std::pair{x, y};
      }
    }
  }
  return std::nullopt;
}

// Runs visit(x, y) on each pixel of the rectangle, row by row.
template <typename Visit>
void forEachPixel(const PixelRect& rect, Visit&& visit) {
  findPixel(rect, [&](std::int32_t x, std::int32_t y) {
    visit(x, y);
    return false;
  });
}

// A pixel's place in a row-major buffer over a rectangle.
inline std::size_t slotIn(const PixelRect& rect, std::int32_t x, std::int32_t y) {
  return (static_cast<std::size_t>(y - rect.y) * static_cast<std::size_t>(rect.width)) +
         static_cast<std::size_t>(x - rect.x);
}

inline bool inImage(const assets::IndexedImage& image, std::int32_t x, std::int32_t y) {
  return x >= 0 && y >= 0 && std::cmp_less(x, image.width) && std::cmp_less(y, image.height);
}

// A pixel's index in an image.
template <typename Image>
  requires std::same_as<std::remove_const_t<Image>, assets::IndexedImage>
auto& indexAt(Image& image, std::int32_t x, std::int32_t y) {
  return image.indices[(static_cast<std::size_t>(y) * image.width) + static_cast<std::size_t>(x)];
}

// Pixels of a rectangle by their place in it (slotIn), with their new colours.
using SlotColors = std::vector<std::pair<std::size_t, Color>>;

// Colours of the image as floats over a rectangle, with the pixels a sign changed.
class Canvas {
public:
  Canvas(const assets::IndexedImage& image, std::span<const assets::PaletteColor> palette,
         PixelRect rect);

  [[nodiscard]] const PixelRect& rect() const { return rect_; }
  [[nodiscard]] Color imageColor(std::int32_t x, std::int32_t y) const;
  [[nodiscard]] Color& at(std::int32_t x, std::int32_t y) { return colors_[slotIn(rect_, x, y)]; }
  void set(std::int32_t x, std::int32_t y, const Color& color);
  [[nodiscard]] bool changed(std::int32_t x, std::int32_t y) const {
    return changed_[slotIn(rect_, x, y)];
  }
  // A pixel made see-through by a transparent clear, until a letter is drawn on it.
  void makeClear(std::int32_t x, std::int32_t y);
  [[nodiscard]] bool isClear(std::int32_t x, std::int32_t y) const {
    return clear_[slotIn(rect_, x, y)];
  }
  void setOpaque(std::int32_t x, std::int32_t y, const Color& color);

private:
  const assets::IndexedImage* image_;
  std::span<const assets::PaletteColor> palette_;
  PixelRect rect_;
  std::vector<Color> colors_;
  std::vector<bool> changed_;
  std::vector<bool> clear_;
};

void setSlots(Canvas& canvas, const PixelRect& rect, const SlotColors& colors);

} // namespace dwe::signs::painter
