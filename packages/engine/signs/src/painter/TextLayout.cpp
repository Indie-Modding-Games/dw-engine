#include "TextLayout.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

#include "LineBreaks.hpp"
#include "TextBlock.hpp"

namespace dwe::signs::painter {

namespace {

constexpr float SmallestSize = 1.0F;
constexpr float ReferenceSize = 100.0F;
constexpr float DefaultLetterExtent = 0.72F;
constexpr std::size_t MostLines = 4;
constexpr float TieMargin = 1.01F;

// The letters' extent across the lines at size 1: a capital's height, or an ideograph's when the
// text has any (its width for vertical text).
float letterExtent(const SignFont& font, std::string_view text, bool vertical) {
  const std::string_view alphabet = vertical ? "M" : "H";
  const bool cjk = std::ranges::any_of(decodeUtf8(text), isCjk);
  TextLine line = font.drawLine(cjk ? "\xE5\x9B\xBD" : alphabet, ReferenceSize, 0.0F);
  if (line.ink.width == 0) {
    line = font.drawLine(alphabet, ReferenceSize, 0.0F);
  }
  const auto extent = static_cast<float>(vertical ? line.ink.width : line.ink.height);
  return extent > 0.0F ? extent / ReferenceSize : DefaultLetterExtent;
}

float shrinkToFit(const Sign& sign, const SignFont& font, std::span<const std::string> lines,
                  float size, PixelPoint room) {
  if (!sign.fit) {
    return size;
  }
  for (int attempt = 0; attempt < 12 && size > SmallestSize; ++attempt) {
    const PixelPoint ink = measure(sign, font, lines, size).ink;
    const float shrink = std::min(room.x / std::max(ink.x, 0.01F), room.y / std::max(ink.y, 0.01F));
    if (shrink >= 1.0F) {
      break;
    }
    size = std::max(size * std::min(shrink, 0.995F), SmallestSize);
  }
  return size;
}

// The box's margins and room for a number of lines, and the size that fills its cross side.
class BoxFit {
public:
  BoxFit(const Sign& sign, PixelPoint box)
      : sign_(&sign), box_(box), cross_(sign.vertical ? box.x : box.y) {}

  [[nodiscard]] PixelPoint room(std::size_t lines) const {
    const float margin = this->margin(lines);
    return sign_->vertical ? PixelPoint{.x = box_.x, .y = box_.y - (2.0F * margin)}
                           : PixelPoint{.x = box_.x - (2.0F * margin), .y = box_.y};
  }

  [[nodiscard]] float base(std::size_t lines, float extent, float step) const {
    const float count = sign_->vertical ? 1.0F : static_cast<float>(lines);
    return sign_->size.value_or(std::max(cross_ - (2.0F * margin(lines)), 1.0F) /
                                (extent + ((count - 1.0F) * step)));
  }

private:
  [[nodiscard]] float margin(std::size_t lines) const {
    return cross_ * SignMarginRatio /
           static_cast<float>(sign_->vertical ? 1 : std::max<std::size_t>(lines, 1));
  }

  const Sign* sign_;
  PixelPoint box_;
  float cross_;
};

// The breaks that let the text be drawn largest; near ties go to fewer lines.
template <typename SizeFor>
std::vector<std::string> bestBreaks(const Sign& sign, std::string_view text,
                                    std::vector<std::string> given, SizeFor&& sizeFor) {
  const std::size_t maxLines = std::max(static_cast<std::size_t>(sign.lines), given.size());
  float best = -1.0F;
  std::vector<std::string> chosen = std::move(given);
  for (std::vector<std::string>& lines :
       arrangements(piecesOf(text), std::min<std::size_t>(maxLines, MostLines))) {
    const float size = sizeFor(lines);
    if (size > best * TieMargin || (size > best / TieMargin && lines.size() < chosen.size())) {
      best = size;
      chosen = std::move(lines);
    }
  }
  return chosen;
}

} // namespace

Measured measure(const Sign& sign, const SignFont& font, std::span<const std::string> lines,
                 float size) {
  const auto scale = static_cast<float>(Supersample);
  const Block block =
      layOut(font, lines, size * scale, sign.letterSpacing * scale, sign.lineSpacing);
  const float effects = (sign.style.outline ? 2.0F * sign.style.outline->width : 0.0F) +
                        (sign.style.glow ? 2.0F * sign.style.glow->radius : 0.0F);
  Measured measured{.ink = {.x = (block.width / scale) + effects,
                            .y = ((block.bottom - block.top) / scale) + effects}};
  for (const TextLine& line : block.lines) {
    measured.missing += line.missing;
  }
  return measured;
}

SignTextLayout layOutInBox(const Sign& sign, std::string_view text, const SignFont& font,
                           PixelPoint box) {
  SignTextLayout layout;
  layout.box = box;
  const BoxFit fit{sign, box};
  layout.room = fit.room(1);
  if (text.empty()) {
    return layout;
  }
  layout.lines = linesOf(text, sign.vertical);
  const float step = font.lineHeight(ReferenceSize) / ReferenceSize * sign.lineSpacing;
  const float extent = letterExtent(font, text, sign.vertical);
  const auto sizeFor = [&](const std::vector<std::string>& lines) {
    return shrinkToFit(sign, font, lines, fit.base(lines.size(), extent, step),
                       fit.room(lines.size()));
  };
  std::vector<std::string> lines =
      !sign.fit || sign.vertical ? layout.lines : bestBreaks(sign, text, layout.lines, sizeFor);
  layout.room = fit.room(lines.size());
  layout.baseSize = fit.base(lines.size(), extent, step);
  layout.size = shrinkToFit(sign, font, lines, layout.baseSize, layout.room);
  layout.lines = std::move(lines);
  const float legible = SignLegibleLetter / extent;
  layout.floorSize =
      layout.baseSize < legible ? 0.0F : std::min(layout.baseSize * SignFloorRatio, legible);
  const Measured measured = measure(sign, font, layout.lines, layout.size);
  layout.ink = measured.ink;
  layout.missing = measured.missing;
  return layout;
}

} // namespace dwe::signs::painter
