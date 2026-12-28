#include "Paint.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "Blur.hpp"
#include "Canvas.hpp"
#include "Clear.hpp"
#include "Quantizer.hpp"
#include "SignGeometry.hpp"
#include "TextBlock.hpp"
#include "Upright.hpp"

namespace dwe::signs::painter {

namespace {

// Samples per image pixel and axis when the text is mapped onto the image.
constexpr std::int32_t PixelSamples = 4;
// Coverage below this leaves a pixel as the clear made it.
constexpr float Untouched = 1.0F / 48.0F;

// How much of a pixel the letters, their outline and their glow cover.
struct Cover {
  float letters = 0.0F;
  float outline = 0.0F;
  float glow = 0.0F;
};

// The clear's rectangle: its own, the quad's bounds, or the sign's region.
PixelRect clearRectOf(const Sign& sign) {
  if (!sign.clear.quad || sign.clear.rect) {
    return sign.clear.rect.value_or(sign.region);
  }
  const auto& quad = *sign.clear.quad;
  const auto [left, right] = std::ranges::minmax({quad[0].x, quad[1].x, quad[2].x, quad[3].x});
  const auto [top, bottom] = std::ranges::minmax({quad[0].y, quad[1].y, quad[2].y, quad[3].y});
  return {.x = static_cast<std::int32_t>(std::floor(left)),
          .y = static_cast<std::int32_t>(std::floor(top)),
          .width = static_cast<std::int32_t>(std::ceil(right) - std::floor(left)),
          .height = static_cast<std::int32_t>(std::ceil(bottom) - std::floor(top))};
}

// The palette's see-through colour, for a transparent clear.
std::optional<std::uint8_t> seeThroughOf(std::span<const assets::PaletteColor> palette) {
  const auto found = std::ranges::find_if(
      palette, [](const assets::PaletteColor& color) { return color.alpha == 0; });
  if (found == palette.end()) {
    return std::nullopt;
  }
  return static_cast<std::uint8_t>(found - palette.begin());
}

// `at` is the pixel's top left corner and `side` how long it is.
Cover coverAt(const Upright& upright, const Matrix& toBox, PixelPoint box, PixelPoint at,
              float side) {
  const auto scale = static_cast<float>(Supersample);
  Cover cover;
  const PixelRect samples{.x = 0, .y = 0, .width = PixelSamples, .height = PixelSamples};
  forEachPixel(samples, [&](std::int32_t sx, std::int32_t sy) {
    const auto unit = mapPoint(toBox, at.x + (side * (sx + 0.5) / PixelSamples),
                               at.y + (side * (sy + 0.5) / PixelSamples));
    if (!unit) {
      return;
    }
    const float cx = ((unit->x * box.x) + upright.pad) * scale;
    const float cy = ((unit->y * box.y) + upright.pad) * scale;
    cover.letters += sample(upright.fill, cx, cy);
    if (upright.outline.width > 0) {
      cover.outline += sample(upright.outline, cx, cy);
    }
    if (upright.glow.width > 0) {
      cover.glow += sample(upright.glow, cx, cy);
    }
  });
  constexpr auto Samples = static_cast<float>(PixelSamples * PixelSamples);
  return {.letters = cover.letters / Samples,
          .outline = cover.outline / Samples,
          .glow = cover.glow / Samples};
}

void blend(Canvas& canvas, const Sign& sign, std::int32_t x, std::int32_t y, const Cover& cover) {
  const Color fill = colorOf(sign.style.color);
  if (canvas.isClear(x, y)) {
    // Nothing to blend with: the pixel is a letter (or its outline) or stays see-through.
    if (cover.letters >= 0.5F) {
      canvas.setOpaque(x, y, fill);
    } else if (sign.style.outline && cover.outline >= 0.5F) {
      canvas.setOpaque(x, y, colorOf(sign.style.outline->color));
    }
    return;
  }
  Color color = canvas.at(x, y);
  if (sign.style.glow) {
    color = mix(color, colorOf(sign.style.glow->color), std::clamp(cover.glow, 0.0F, 1.0F));
  }
  if (sign.style.outline) {
    color = mix(color, colorOf(sign.style.outline->color),
                std::clamp(cover.outline, 0.0F, 1.0F) *
                    (static_cast<float>(sign.style.outline->color.alpha) / 255.0F));
  }
  const float fillAlpha = static_cast<float>(sign.style.color.alpha) / 255.0F;
  color = mix(color, fill, std::clamp(cover.letters, 0.0F, 1.0F) * fillAlpha);
  canvas.set(x, y, color);
}

void drawLetters(Canvas& canvas, const Sign& sign, const SignTextLayout& layout,
                 const SignFont& font, const PixelRect& region) {
  const auto placed = placeBox(sign);
  const std::optional<Matrix> toBox = invert(squareToQuad(placed.first));
  if (!toBox) {
    return;
  }
  const Upright upright = drawUpright(sign, layout, font);
  forEachPixel(region, [&](std::int32_t x, std::int32_t y) {
    const Cover cover = coverAt(upright, *toBox, placed.second,
                                {static_cast<float>(x), static_cast<float>(y)}, 1.0F);
    if (std::max({cover.letters, cover.outline, cover.glow}) < Untouched) {
      return;
    }
    blend(canvas, sign, x, y, cover);
  });
}

// Puts a colour over a pixel whose colours are multiplied by its alpha.
void putOver(std::span<std::byte, 4> pixel, const assets::PaletteColor& color, float amount) {
  constexpr float Whole = 255.0F;
  const float alpha = std::clamp(amount, 0.0F, 1.0F) * (static_cast<float>(color.alpha) / Whole);
  const std::array<float, 4> over{static_cast<float>(color.red), static_cast<float>(color.green),
                                  static_cast<float>(color.blue), Whole};
  for (std::size_t channel = 0; channel < over.size(); ++channel) {
    const float under = std::to_integer<std::uint8_t>(pixel[channel]);
    pixel[channel] =
        static_cast<std::byte>(std::lround((over.at(channel) * alpha) + (under * (1.0F - alpha))));
  }
}

PixelRect writeBack(assets::IndexedImage& image, Canvas& canvas, Quantizer& quantizer,
                    std::optional<std::uint8_t> seeThrough) {
  PixelRect changed{};
  forEachPixel(canvas.rect(), [&](std::int32_t x, std::int32_t y) {
    if (!canvas.changed(x, y)) {
      return;
    }
    indexAt(image, x, y) = canvas.isClear(x, y) ? *seeThrough : quantizer.nearest(canvas.at(x, y));
    changed = unite(changed, {.x = x, .y = y, .width = 1, .height = 1});
  });
  return changed;
}

} // namespace

PixelRect paintLaidOut(assets::IndexedImage& image, std::span<const assets::PaletteColor> palette,
                       const Sign& sign, const SignTextLayout& layout, const SignFont& font,
                       const assets::IndexedImage* original) {
  const PixelRect bounds = boundsOf(image);
  const PixelRect region = intersect(sign.region, bounds);
  const PixelRect cleared = intersect(clearRectOf(sign), bounds);
  const PixelRect touched = unite(region, cleared);
  if (empty(touched) || palette.empty()) {
    return {};
  }
  const bool sameSize =
      original != nullptr && original->width == image.width && original->height == image.height;
  Quantizer quantizer{
      palette, allowedIndices(sameSize ? *original : image, palette, touched, sign.style.colors)};
  if (!quantizer.usable()) {
    return {};
  }
  // Without a see-through colour there is nothing for a transparent clear to clear to.
  const std::optional<std::uint8_t> seeThrough = seeThroughOf(palette);
  if (sign.clear.mode == SignClear::Mode::Transparent && !seeThrough) {
    return {};
  }
  Canvas canvas{image, palette, touched};
  clear(canvas, image, sign.clear, cleared);
  if (!empty(region) && !layout.lines.empty()) {
    drawLetters(canvas, sign, layout, font, region);
  }
  return writeBack(image, canvas, quantizer, seeThrough);
}

void paintWord(assets::Image& sheet, const WordPlace& place, const Sign& sign,
               const SignTextLayout& layout, const SignFont& font) {
  const auto placed = placeBox(sign);
  const std::optional<Matrix> toBox = invert(squareToQuad(placed.first));
  if (!toBox || layout.lines.empty()) {
    return;
  }
  const Upright upright = drawUpright(sign, layout, font);
  const float side = 1.0F / static_cast<float>(place.scale);
  const PixelRect cell{.x = 0,
                       .y = 0,
                       .width = sign.region.width * place.scale,
                       .height = sign.region.height * place.scale};
  forEachPixel(cell, [&](std::int32_t x, std::int32_t y) {
    const PixelPoint at{static_cast<float>(sign.region.x) + (static_cast<float>(x) * side),
                        static_cast<float>(sign.region.y) + (static_cast<float>(y) * side)};
    if (place.shows && !place.shows(at)) {
      return;
    }
    const Cover cover = coverAt(upright, *toBox, placed.second, at, side);
    const std::size_t slot =
        (static_cast<std::size_t>(place.top + y) * sheet.width) + static_cast<std::size_t>(x);
    const auto pixel = std::span{sheet.pixels}.subspan(slot * 4).first<4>();
    if (sign.style.glow) {
      putOver(pixel, sign.style.glow->color, cover.glow);
    }
    if (sign.style.outline) {
      putOver(pixel, sign.style.outline->color, cover.outline);
    }
    putOver(pixel, sign.style.color, cover.letters);
  });
}

} // namespace dwe::signs::painter
