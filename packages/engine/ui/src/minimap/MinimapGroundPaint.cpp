#include <UiMinimapGround.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stop_token>
#include <utility>
#include <vector>

#include "minimap/MinimapCells.hpp"
#include "minimap/MinimapPixels.hpp"

namespace dwe::ui {
namespace {

// The outline's softness and the samples a cell it is measured with: a wide map's is rounder.
constexpr float StillSoftness = 0.45F;
constexpr float FollowSoftness = 1.0F;
constexpr int StillSamples = 8;
constexpr int FollowSamples = 4;

// The outline's width, in parts of the disc's radius.
constexpr float EdgeShare = 0.026F;
// How much of an exit's softened cell counts as exit, and how quickly its colour comes in.
constexpr float ExitFrom = 0.18F;
constexpr float ExitRamp = 5.0F;

// A field of numbers over the stage's cells, `samples` of them a cell each way.
struct Field {
  int samples = 1;
  int width = 0;
  int height = 0;
  std::vector<float> values;

  // Between the samples round (column, row), in cells from the stage's first one.
  [[nodiscard]] float at(float column, float row) const {
    const float x = std::clamp((column * static_cast<float>(samples)) - 0.5F, 0.0F,
                               static_cast<float>(width - 1));
    const float y = std::clamp((row * static_cast<float>(samples)) - 0.5F, 0.0F,
                               static_cast<float>(height - 1));
    const int left = static_cast<int>(x);
    const int top = static_cast<int>(y);
    const int right = std::min(left + 1, width - 1);
    const int bottom = std::min(top + 1, height - 1);
    const float over = x - static_cast<float>(left);
    const float down = y - static_cast<float>(top);
    return std::lerp(std::lerp(value(left, top), value(right, top), over),
                     std::lerp(value(left, bottom), value(right, bottom), over), down);
  }

  [[nodiscard]] float value(int x, int y) const {
    return values[(static_cast<std::size_t>(y) * static_cast<std::size_t>(width)) +
                  static_cast<std::size_t>(x)];
  }
};

// What `kernel` makes of the values round the place `at` of a line.
float softValue(std::span<const float> line, std::span<const float> kernel, int at) {
  const int reach = static_cast<int>(kernel.size()) - 1;
  const int first = std::max(at - reach, 0);
  const int last = std::min(at + reach, static_cast<int>(line.size()) - 1);
  float sum = 0.0F;
  for (int from = first; from <= last; ++from) {
    sum += line[static_cast<std::size_t>(from)] *
           kernel[static_cast<std::size_t>(std::abs(from - at))];
  }
  return sum;
}

// Softens the values along `step`, `lines` lines of `count` values.
void soften(std::vector<float>& values, std::span<const float> kernel, int count, std::size_t step,
            int lines, std::size_t lineStep) {
  std::vector<float> line(static_cast<std::size_t>(count));
  for (int index = 0; index < lines; ++index) {
    const std::size_t start = static_cast<std::size_t>(index) * lineStep;
    for (std::size_t at = 0; at < line.size(); ++at) {
      line[at] = values[start + (at * step)];
    }
    for (std::size_t at = 0; at < line.size(); ++at) {
      values[start + (at * step)] = softValue(line, kernel, static_cast<int>(at));
    }
  }
}

// How much of each place is one of the wanted cells, softened: half on the outline.
template <typename Wanted>
Field softened(const MinimapGrid& grid, const MinimapStage& stage, Wanted wanted) {
  const int samples = stage.still ? StillSamples : FollowSamples;
  const float softness =
      (stage.still ? StillSoftness : FollowSoftness) * static_cast<float>(samples);
  Field field{.samples = samples,
              .width = stage.layout.columns * samples,
              .height = stage.layout.rows * samples,
              .values = {}};
  field.values.reserve(static_cast<std::size_t>(field.width) *
                       static_cast<std::size_t>(field.height));
  for (int y = 0; y < field.height; ++y) {
    const int row = stage.layout.firstRow + (y / samples);
    for (int x = 0; x < field.width; ++x) {
      const int column = stage.layout.firstColumn + (x / samples);
      const bool inside = column >= 0 && row >= 0 && column < grid.columns && row < grid.rows;
      field.values.push_back(inside && wanted(grid.cells[indexOf(grid, column, row)]) ? 1.0F
                                                                                      : 0.0F);
    }
  }
  std::vector<float> kernel;
  const int reach = static_cast<int>(std::ceil(softness * 3.0F));
  float total = 0.0F;
  for (int offset = 0; offset <= reach; ++offset) {
    const float at = static_cast<float>(offset) / softness;
    kernel.push_back(std::exp(-0.5F * at * at));
    total += kernel.back() * (offset == 0 ? 1.0F : 2.0F);
  }
  for (float& weight : kernel) {
    weight /= total;
  }
  const auto width = static_cast<std::size_t>(field.width);
  soften(field.values, kernel, field.width, 1, field.height, width);
  soften(field.values, kernel, field.height, width, field.width, 1);
  return field;
}

// A colour in the making, multiplied by its alpha.
struct Paint {
  std::array<float, 3> rgb{};
  float alpha = 0.0F;

  void cover(const std::array<float, 3>& colour, float strength) {
    for (std::size_t channel = 0; channel < rgb.size(); ++channel) {
      rgb.at(channel) = (colour.at(channel) * strength) + (rgb.at(channel) * (1.0F - strength));
    }
    alpha = strength + (alpha * (1.0F - strength));
  }

  [[nodiscard]] std::uint32_t rgba() const {
    std::uint32_t made = 0;
    for (const float channel : rgb) {
      const float straight = alpha > 0.0F ? channel / alpha : 0.0F;
      made = (made << 8U) |
             static_cast<std::uint32_t>(std::lround(std::clamp(straight, 0.0F, 1.0F) * 255.0F));
    }
    return (made << 8U) |
           static_cast<std::uint32_t>(std::lround(std::clamp(alpha, 0.0F, 1.0F) * 255.0F));
  }
};

struct Colour {
  std::array<float, 3> rgb{};
  float alpha = 0.0F;
};

Colour colourOf(std::uint32_t rgba) {
  const auto part = [rgba](unsigned shift) {
    return static_cast<float>((rgba >> shift) & 0xFFU) / 255.0F;
  };
  return {.rgb = {part(24U), part(16U), part(8U)}, .alpha = part(0U)};
}

// The map's picture as the grid sees it, softened a little on a wide map.
class PictureView {
public:
  PictureView(const MinimapPicture& picture, bool soft) : picture_{&picture}, soft_{soft} {}

  // Its colour at a place of the grid, in cells, times `brightness`. Past its edges the ground
  // takes the edge's colour, and what lies round it none.
  [[nodiscard]] std::optional<std::array<float, 3>> at(float column, float row, float brightness,
                                                       bool ground) const {
    if (picture_->empty()) {
      return std::nullopt;
    }
    const auto& to = picture_->fromGrid;
    const float w = (to[6] * column) + (to[7] * row) + to[8];
    if (w <= 0.0F) {
      return std::nullopt;
    }
    float u = ((to[0] * column) + (to[1] * row) + to[2]) / w;
    float v = ((to[3] * column) + (to[4] * row) + to[5]) / w;
    if (ground) {
      u = std::clamp(u, 0.0F, 1.0F);
      v = std::clamp(v, 0.0F, 1.0F);
    } else if (u < 0.0F || v < 0.0F || u >= 1.0F || v >= 1.0F) {
      return std::nullopt;
    }
    const float x = (u * static_cast<float>(picture_->image.width)) - 0.5F;
    const float y = (v * static_cast<float>(picture_->image.height)) - 0.5F;
    std::array<float, 3> sum{};
    if (soft_) {
      constexpr float Spread = 0.9F;
      for (const auto [stepX, stepY] :
           {std::pair{-1.0F, -1.0F}, {1.0F, -1.0F}, {-1.0F, 1.0F}, {1.0F, 1.0F}}) {
        add(sum, x + (stepX * Spread), y + (stepY * Spread), brightness / 4.0F);
      }
    } else {
      add(sum, x, y, brightness);
    }
    return sum;
  }

private:
  void add(std::array<float, 3>& sum, float x, float y, float weight) const {
    const assets::Image& image = picture_->image;
    const float inX = std::clamp(x, 0.0F, static_cast<float>(image.width - 1));
    const float inY = std::clamp(y, 0.0F, static_cast<float>(image.height - 1));
    const auto left = static_cast<std::uint32_t>(inX);
    const auto top = static_cast<std::uint32_t>(inY);
    const float over = inX - static_cast<float>(left);
    const float down = inY - static_cast<float>(top);
    const std::uint32_t right = std::min(left + 1, image.width - 1);
    const std::uint32_t bottom = std::min(top + 1, image.height - 1);
    for (std::size_t channel = 0; channel < sum.size(); ++channel) {
      const auto texel = [&](std::uint32_t column, std::uint32_t row) {
        const std::size_t at = (((static_cast<std::size_t>(row) * image.width) + column) * 4U);
        return static_cast<float>(std::to_integer<int>(image.pixels[at + channel])) / 255.0F;
      };
      sum.at(channel) +=
          weight * std::lerp(std::lerp(texel(left, top), texel(right, top), over),
                             std::lerp(texel(left, bottom), texel(right, bottom), over), down);
    }
  }

  const MinimapPicture* picture_;
  bool soft_;
};

// Paints the stage's part of a grid, pixel by pixel.
class GroundPainter {
public:
  GroundPainter(const MinimapGrid& grid, const MinimapStage& stage, const MinimapGroundStyle& style,
                float pixels)
      : ground_{
            softened(grid, stage, [](MinimapCell cell) { return cell != MinimapCell::Blocked; })},
        exits_{softened(grid, stage, [](MinimapCell cell) { return cell == MinimapCell::Exit; })},
        picture_{grid.picture, !stage.still}, style_{style}, floor_{colourOf(style.floor)},
        edge_{colourOf(style.edge)}, exit_{colourOf(style.exit)},
        firstColumn_{static_cast<float>(stage.layout.firstColumn)},
        firstRow_{static_cast<float>(stage.layout.firstRow)}, pixels_{pixels},
        edgeWidth_{EdgeShare * stage.viewRadius / grid.cellSize * pixels} {}

  // The colour at a place of the stage, in cells from its first one.
  [[nodiscard]] std::uint32_t at(float column, float row) const {
    const float inside = pixelsInside(column, row);
    const float onGround = std::clamp(inside + 0.5F, 0.0F, 1.0F);
    Paint paint;
    if (style_.around > 0.0F && onGround < 1.0F) {
      if (const auto seen =
              picture_.at(firstColumn_ + column, firstRow_ + row, style_.dim, false)) {
        paint.cover(*seen, style_.around * (1.0F - onGround));
      }
    }
    if (onGround > 0.0F) {
      const Colour floor = floorAt(column, row);
      paint.cover(floor.rgb, onGround * floor.alpha);
      const float way = std::clamp((exits_.at(column, row) - ExitFrom) * ExitRamp, 0.0F, 1.0F);
      paint.cover(exit_.rgb, way * onGround * exit_.alpha);
    }
    const float line =
        std::clamp((edgeWidth_ / 2.0F) - std::abs(inside - (edgeWidth_ / 2.0F)) + 0.5F, 0.0F,
                   std::min(edgeWidth_, 1.0F));
    paint.cover(edge_.rgb, line * edge_.alpha);
    return paint.rgba();
  }

private:
  // Pixels from the outline, more than 0 on the ground.
  [[nodiscard]] float pixelsInside(float column, float row) const {
    const float step = 0.5F / static_cast<float>(ground_.samples);
    const float slope =
        std::hypot(ground_.at(column + step, row) - ground_.at(column - step, row),
                   ground_.at(column, row + step) - ground_.at(column, row - step)) /
        (2.0F * step);
    return (ground_.at(column, row) - 0.5F) / std::max(slope, 1e-3F) * pixels_;
  }

  // The floor's colour with the map's picture on it.
  [[nodiscard]] Colour floorAt(float column, float row) const {
    Colour colour = floor_;
    if (style_.picture <= 0.0F) {
      return colour;
    }
    if (const auto seen = picture_.at(firstColumn_ + column, firstRow_ + row, style_.gain, true)) {
      for (std::size_t channel = 0; channel < colour.rgb.size(); ++channel) {
        colour.rgb.at(channel) =
            std::lerp(floor_.rgb.at(channel), seen->at(channel), style_.picture);
      }
      colour.alpha = std::max(colour.alpha, style_.picture);
    }
    return colour;
  }

  Field ground_;
  Field exits_;
  PictureView picture_;
  MinimapGroundStyle style_;
  Colour floor_;
  Colour edge_;
  Colour exit_;
  float firstColumn_;
  float firstRow_;
  float pixels_;
  float edgeWidth_;
};

} // namespace

assets::Image paintMinimapGround(const MinimapGrid& grid, const MinimapStage& stage,
                                 const MinimapGroundStyle& style, int pixelsPerCell,
                                 const std::stop_token& stop) {
  const auto side = static_cast<std::uint32_t>(std::max(pixelsPerCell, 1));
  const auto pixels = static_cast<float>(side);
  const GroundPainter painter{grid, stage, style, pixels};
  assets::Image image{.width = static_cast<std::uint32_t>(stage.layout.columns) * side,
                      .height = static_cast<std::uint32_t>(stage.layout.rows) * side,
                      .pixels = {}};
  image.pixels.resize(static_cast<std::size_t>(image.width) * image.height * 4U);
  for (std::uint32_t y = 0; y < image.height; ++y) {
    if (stop.stop_requested()) {
      return {};
    }
    for (std::uint32_t x = 0; x < image.width; ++x) {
      putPixel(image, x, y,
               painter.at((static_cast<float>(x) + 0.5F) / pixels,
                          (static_cast<float>(y) + 0.5F) / pixels));
    }
  }
  return image;
}

} // namespace dwe::ui
