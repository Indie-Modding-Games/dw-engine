#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <utility>

#include "Clear.hpp"
#include "Grain.hpp"

namespace dwe::signs::painter {

namespace {

bool inside(const PixelRect& rect, std::int32_t x, std::int32_t y) {
  return x >= rect.x && y >= rect.y && x < rect.x + rect.width && y < rect.y + rect.height;
}

// The board's colour: the clear's own, or that of the commonest index in the area.
Color boardKey(const Canvas& canvas, const assets::IndexedImage& image, const SignClear& how,
               const PixelRect& rect, const std::vector<bool>& area) {
  if (how.color) {
    return colorOf(*how.color);
  }
  std::unordered_map<std::uint8_t, std::size_t> counts;
  std::uint8_t commonest = 0;
  std::size_t most = 0;
  forEachPixel(rect, [&](std::int32_t x, std::int32_t y) {
    if (!area[slotIn(rect, x, y)]) {
      return;
    }
    const std::uint8_t index = indexAt(image, x, y);
    if (++counts[index] > most) {
      most = counts[index];
      commonest = index;
    }
  });
  if (most == 0) {
    return {};
  }
  const auto found = findPixel(rect, [&](std::int32_t x, std::int32_t y) {
    return area[slotIn(rect, x, y)] && indexAt(image, x, y) == commonest;
  });
  return found ? canvas.imageColor(found->first, found->second) : Color{};
}

// Whether a pixel has a missing pixel among its eight neighbours (or is one).
bool touchesMissing(const PixelRect& rect, const std::vector<bool>& missing, std::int32_t x,
                    std::int32_t y) {
  for (std::int32_t dy = -1; dy <= 1; ++dy) {
    for (std::int32_t dx = -1; dx <= 1; ++dx) {
      if (inside(rect, x + dx, y + dy) && missing[slotIn(rect, x + dx, y + dy)]) {
        return true;
      }
    }
  }
  return false;
}

// The missing pixels grown by one pixel into the area.
std::vector<bool> grownOnce(const PixelRect& rect, const std::vector<bool>& area,
                            const std::vector<bool>& missing) {
  std::vector<bool> grown = missing;
  forEachPixel(rect, [&](std::int32_t x, std::int32_t y) {
    const std::size_t at = slotIn(rect, x, y);
    if (area[at] && !missing[at] && touchesMissing(rect, missing, x, y)) {
      grown[at] = true;
    }
  });
  return grown;
}

// The mean colour of a pixel's neighbours in the area that are not missing, if it has any.
std::optional<Color> neighbourMean(Canvas& canvas, const PixelRect& rect,
                                   const std::vector<bool>& area, const std::vector<bool>& missing,
                                   std::int32_t x, std::int32_t y) {
  Color sum{};
  float count = 0.0F;
  for (std::int32_t dy = -1; dy <= 1; ++dy) {
    for (std::int32_t dx = -1; dx <= 1; ++dx) {
      const std::int32_t nx = x + dx;
      const std::int32_t ny = y + dy;
      if (!inside(rect, nx, ny) || !area[slotIn(rect, nx, ny)] || missing[slotIn(rect, nx, ny)]) {
        continue;
      }
      sum = sum + canvas.at(nx, ny);
      count += 1.0F;
    }
  }
  return count > 0.0F ? std::optional{sum / count} : std::nullopt;
}

using Filled = std::vector<std::pair<std::size_t, Color>>;

// The missing pixels next to known ones, each with the mean colour of those neighbours.
Filled nextRing(Canvas& canvas, const PixelRect& rect, const std::vector<bool>& area,
                const std::vector<bool>& missing) {
  Filled filled;
  forEachPixel(rect, [&](std::int32_t x, std::int32_t y) {
    if (!missing[slotIn(rect, x, y)]) {
      return;
    }
    if (const auto mean = neighbourMean(canvas, rect, area, missing, x, y)) {
      filled.emplace_back(slotIn(rect, x, y), *mean);
    }
  });
  return filled;
}

void paintMissing(Canvas& canvas, const PixelRect& rect, const std::vector<bool>& missing,
                  const Color& key) {
  forEachPixel(rect, [&](std::int32_t x, std::int32_t y) {
    if (missing[slotIn(rect, x, y)]) {
      canvas.set(x, y, key);
    }
  });
}

// Fills the missing pixels a ring at a time from the outside in; letters that cover the whole
// area take the board's colour.
void fillInward(Canvas& canvas, const PixelRect& rect, const std::vector<bool>& area,
                std::vector<bool> missing, const Color& key) {
  bool left = true;
  while (left) {
    const Filled filled = nextRing(canvas, rect, area, missing);
    if (filled.empty()) {
      paintMissing(canvas, rect, missing, key);
      return;
    }
    for (const auto& [at, color] : filled) {
      canvas.set(rect.x + static_cast<std::int32_t>(at % static_cast<std::size_t>(rect.width)),
                 rect.y + static_cast<std::int32_t>(at / static_cast<std::size_t>(rect.width)),
                 color);
      missing[at] = false;
    }
    left = std::ranges::contains(missing, true);
  }
}

} // namespace

void diffuse(Canvas& canvas, const assets::IndexedImage& image, const SignClear& how,
             const PixelRect& rect, const std::vector<bool>& area) {
  const Color key = boardKey(canvas, image, how, rect, area);
  std::vector<bool> missing(area.size(), false);
  forEachPixel(rect, [&](std::int32_t x, std::int32_t y) {
    missing[slotIn(rect, x, y)] =
        area[slotIn(rect, x, y)] && distance(canvas.imageColor(x, y), key) > how.tolerance;
  });
  for (std::int32_t step = 0; step < how.grow; ++step) {
    missing = grownOnce(rect, area, missing);
  }
  const std::vector<bool> removed = missing;
  fillInward(canvas, rect, area, missing, key);
  addGrain(canvas, rect, area, removed, how.tolerance);
}

} // namespace dwe::signs::painter
