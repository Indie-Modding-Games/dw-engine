#include "Clear.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>

#include "SignGeometry.hpp"

namespace dwe::signs::painter {

namespace {

// The pixels just outside a rectangle, or its own edge where the image ends.
struct Ring {
  std::int32_t left;
  std::int32_t right;
  std::int32_t top;
  std::int32_t bottom;
};

Ring ringOf(const PixelRect& rect, const assets::IndexedImage& image) {
  const auto width = static_cast<std::int32_t>(image.width);
  const auto height = static_cast<std::int32_t>(image.height);
  return {.left = rect.x > 0 ? rect.x - 1 : rect.x,
          .right = rect.x + rect.width < width ? rect.x + rect.width : rect.x + rect.width - 1,
          .top = rect.y > 0 ? rect.y - 1 : rect.y,
          .bottom =
              rect.y + rect.height < height ? rect.y + rect.height : rect.y + rect.height - 1};
}

// The pixels of the rectangle the clear may change: all, or those inside the quad.
std::vector<bool> areaOf(const SignClear& how, const PixelRect& rect) {
  std::vector<bool> area(
      static_cast<std::size_t>(rect.width) * static_cast<std::size_t>(rect.height), true);
  if (how.quad) {
    forEachPixel(rect, [&](std::int32_t x, std::int32_t y) {
      area[slotIn(rect, x, y)] =
          insideQuad(*how.quad, static_cast<float>(x) + 0.5F, static_cast<float>(y) + 0.5F);
    });
  }
  return area;
}

// Fill: the clear's colour, or the mean of the pixels around the rectangle.
Color fillColor(const Canvas& canvas, const SignClear& how, const PixelRect& rect,
                const Ring& ring) {
  if (how.color) {
    return colorOf(*how.color);
  }
  Color sum{};
  float count = 0.0F;
  const auto add = [&](std::int32_t x, std::int32_t y) {
    sum = sum + canvas.imageColor(x, y);
    count += 1.0F;
  };
  for (std::int32_t x = rect.x; x < rect.x + rect.width; ++x) {
    add(x, ring.top);
    add(x, ring.bottom);
  }
  for (std::int32_t y = rect.y; y < rect.y + rect.height; ++y) {
    add(ring.left, y);
    add(ring.right, y);
  }
  return sum / count;
}

// Inpaint: the four pixels outside on the pixel's row and column, nearer ones weigh more.
void inpaint(Canvas& canvas, const PixelRect& rect, const Ring& ring) {
  forEachPixel(rect, [&](std::int32_t x, std::int32_t y) {
    const std::array<std::pair<Color, float>, 4> sides{{
        {canvas.imageColor(ring.left, y), 1.0F / static_cast<float>(x - rect.x + 1)},
        {canvas.imageColor(ring.right, y), 1.0F / static_cast<float>(rect.x + rect.width - x)},
        {canvas.imageColor(x, ring.top), 1.0F / static_cast<float>(y - rect.y + 1)},
        {canvas.imageColor(x, ring.bottom), 1.0F / static_cast<float>(rect.y + rect.height - y)},
    }};
    Color sum{};
    float weights = 0.0F;
    for (const auto& [color, weight] : sides) {
      sum = sum + (color * weight);
      weights += weight;
    }
    canvas.set(x, y, sum / weights);
  });
}

} // namespace

void clear(Canvas& canvas, const assets::IndexedImage& image, const SignClear& how,
           const PixelRect& rect) {
  if (how.mode == SignClear::Mode::None || empty(rect)) {
    return;
  }
  const std::vector<bool> area = areaOf(how, rect);
  if (how.mode == SignClear::Mode::Diffuse) {
    diffuse(canvas, image, how, rect, area);
    return;
  }
  if (how.mode == SignClear::Mode::Transparent) {
    forEachPixel(rect, [&](std::int32_t x, std::int32_t y) {
      if (area[slotIn(rect, x, y)]) {
        canvas.makeClear(x, y);
      }
    });
    return;
  }
  const Ring ring = ringOf(rect, image);
  if (how.mode == SignClear::Mode::Fill) {
    const Color fill = fillColor(canvas, how, rect, ring);
    forEachPixel(rect, [&](std::int32_t x, std::int32_t y) {
      if (area[slotIn(rect, x, y)]) {
        canvas.set(x, y, fill);
      }
    });
    return;
  }
  inpaint(canvas, rect, ring);
}

} // namespace dwe::signs::painter
