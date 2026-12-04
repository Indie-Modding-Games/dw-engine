#include "Upright.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "Blur.hpp"
#include "Canvas.hpp"
#include "TextBlock.hpp"

namespace dwe::signs::painter {

namespace {

// A glow's halo is the blurred letters, this much brighter, before its strength.
constexpr float GlowGain = 2.5F;

// The text box inside the upright coverage, in coverage pixels, and the room the layout left
// around the text (in box pixels).
struct Frame {
  float left = 0.0F;
  float top = 0.0F;
  float width = 0.0F;
  float height = 0.0F;
  float marginX = 0.0F;
  float marginY = 0.0F;
  float edge = 0.0F;
  float scale = 0.0F;
};

float blockTopIn(const Frame& frame, const Block& block, VerticalAlign align) {
  const float blockHeight = block.bottom - block.top;
  if (align == VerticalAlign::Top) {
    return frame.top + ((frame.marginY + frame.edge) * frame.scale);
  }
  if (align == VerticalAlign::Bottom) {
    return frame.top + frame.height - blockHeight - ((frame.marginY + frame.edge) * frame.scale);
  }
  return frame.top + ((frame.height - blockHeight) / 2.0F);
}

float lineLeftIn(const Frame& frame, float lineWidth, HorizontalAlign align) {
  if (align == HorizontalAlign::Left) {
    return frame.left + ((frame.marginX + frame.edge) * frame.scale);
  }
  if (align == HorizontalAlign::Right) {
    return frame.left + frame.width - lineWidth - ((frame.marginX + frame.edge) * frame.scale);
  }
  return frame.left + ((frame.width - lineWidth) / 2.0F);
}

void stamp(Coverage& fill, const TextLine& line, std::int32_t originX, std::int32_t originY) {
  const PixelRect ink{
      .x = originX, .y = originY, .width = line.ink.width, .height = line.ink.height};
  forEachPixel(ink, [&](std::int32_t x, std::int32_t y) {
    if (x < 0 || y < 0 || x >= fill.width || y >= fill.height) {
      return;
    }
    float& value =
        fill.values[(static_cast<std::size_t>(y) * static_cast<std::size_t>(fill.width)) +
                    static_cast<std::size_t>(x)];
    value = std::max(value, line.ink.at(x - originX, y - originY));
  });
}

void addEffects(Upright& upright, const Sign& sign, float scale) {
  if (sign.style.outline) {
    upright.outline = dilate(
        upright.fill, static_cast<std::int32_t>(std::lround(sign.style.outline->width * scale)));
  }
  if (sign.style.glow) {
    Coverage glow =
        blur(upright.outline.width > 0 ? upright.outline : upright.fill,
             static_cast<std::int32_t>(std::lround(sign.style.glow->radius * scale / 2.0F)));
    for (float& value : glow.values) {
      value = std::min(1.0F, value * GlowGain) * sign.style.glow->strength;
    }
    upright.glow = std::move(glow);
  }
}

} // namespace

Upright drawUpright(const Sign& sign, const SignTextLayout& layout, const SignFont& font) {
  const PixelPoint box = layout.box;
  const auto scale = static_cast<float>(Supersample);
  const float outlineWidth = sign.style.outline ? sign.style.outline->width : 0.0F;
  const float glowRadius = sign.style.glow ? sign.style.glow->radius : 0.0F;
  Upright upright;
  upright.pad = std::ceil(outlineWidth + (glowRadius * 2.0F) + 1.0F);
  const auto width = static_cast<std::int32_t>(std::ceil((box.x + (2.0F * upright.pad)) * scale));
  const auto height = static_cast<std::int32_t>(std::ceil((box.y + (2.0F * upright.pad)) * scale));
  upright.fill = {.width = width,
                  .height = height,
                  .values = std::vector<float>(static_cast<std::size_t>(width) *
                                               static_cast<std::size_t>(height))};
  const Block block =
      layOut(font, layout.lines, layout.size * scale, sign.letterSpacing * scale, sign.lineSpacing);
  const Frame frame{.left = upright.pad * scale,
                    .top = upright.pad * scale,
                    .width = box.x * scale,
                    .height = box.y * scale,
                    .marginX = (box.x - layout.room.x) / 2.0F,
                    .marginY = (box.y - layout.room.y) / 2.0F,
                    .edge = outlineWidth,
                    .scale = scale};
  const float blockTop = blockTopIn(frame, block, sign.valign);
  for (std::size_t index = 0; index < block.lines.size(); ++index) {
    const TextLine& line = block.lines[index];
    if (line.ink.width == 0) {
      continue;
    }
    const float left = lineLeftIn(frame, static_cast<float>(line.ink.width), sign.align);
    const float top = blockTop + (block.baselines[index] - line.baseline - block.top);
    stamp(upright.fill, line, static_cast<std::int32_t>(std::lround(left)),
          static_cast<std::int32_t>(std::lround(top)));
  }
  addEffects(upright, sign, scale);
  return upright;
}

} // namespace dwe::signs::painter
