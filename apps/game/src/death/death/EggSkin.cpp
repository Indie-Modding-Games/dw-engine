#include "death/death/EggSkin.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <optional>

namespace dwe::app {

namespace {

constexpr float EggTurn = 2.0F * std::numbers::pi_v<float>;
constexpr float Front = 0.5F;
// Corners of one face further apart than this round the egg lie across the back, where the skin's
// left and right edges meet.
constexpr float SeamSpread = 0.5F;
constexpr float AxisReach = 1e-3F;
// The icon is drawn this many times larger and averaged down: a pixel is the egg's when at least
// half of its samples are.
constexpr std::uint32_t IconSamples = 3;
// The drawn icons' egg, inside its outline: 26 x 30 pixels, one pixel below the top.
constexpr glm::vec2 IconEgg{26.0F, 30.0F};
constexpr float IconTop = 1.0F;
// The drawn icons' light: from the top left, in front.
constexpr glm::vec3 IconLight{-0.45F, 0.65F, 0.6F};
constexpr float IconAmbient = 0.55F;
constexpr float IconDiffuse = 0.55F;
constexpr std::size_t Channels = 4;
constexpr float EggChannelMax = 255.0F;

struct Range {
  float low = std::numeric_limits<float>::max();
  float high = std::numeric_limits<float>::lowest();

  void add(float value) {
    low = std::min(low, value);
    high = std::max(high, value);
  }
  [[nodiscard]] float size() const { return std::max(high - low, AxisReach); }
};

struct EggBounds {
  Range x;
  Range y;
};

float turnOf(glm::vec3 point) {
  return Front + (std::atan2(point.x, point.z) / EggTurn);
}

bool onAxis(glm::vec3 point) {
  return std::abs(point.x) + std::abs(point.z) < AxisReach;
}

// How far down the egg a point is, seen from its middle: 0 at the top, 0.5 round the middle, 1 at
// the bottom, as a map's latitude.
float skinV(glm::vec3 point, const Range& height) {
  const float middle = (height.low + height.high) / 2.0F;
  return std::atan2(std::hypot(point.x, point.z), point.y - middle) / std::numbers::pi_v<float>;
}

std::array<float, 4> faceTurns(const BodyFace& face) {
  const std::span corners{face.corners.data(), face.count};
  std::array<float, 4> turns{};
  Range spread;
  for (std::size_t corner = 0; corner < corners.size(); ++corner) {
    if (!onAxis(corners[corner])) {
      turns[corner] = turnOf(corners[corner]);
      spread.add(turns[corner]);
    }
  }
  const bool acrossBack = spread.high - spread.low > SeamSpread;
  float sum = 0.0F;
  float counted = 0.0F;
  for (std::size_t corner = 0; corner < corners.size(); ++corner) {
    if (!onAxis(corners[corner])) {
      turns[corner] += acrossBack && turns[corner] < Front ? 1.0F : 0.0F;
      sum += turns[corner];
      counted += 1.0F;
    }
  }
  // A pole sits on the axis, where every turn meets: it takes its face's.
  const float pole = counted > 0.0F ? sum / counted : Front;
  for (std::size_t corner = 0; corner < corners.size(); ++corner) {
    turns[corner] = onAxis(corners[corner]) ? pole : turns[corner];
  }
  return turns;
}

std::array<std::byte, Channels> texel(const assets::Image& skin, glm::vec2 uv) {
  if (skin.pixels.size() != std::size_t{skin.width} * skin.height * Channels ||
      skin.pixels.empty()) {
    return {};
  }
  const auto column =
      std::min(static_cast<std::uint32_t>(std::max(uv.x, 0.0F) * static_cast<float>(skin.width)),
               skin.width - 1);
  const auto row =
      std::min(static_cast<std::uint32_t>(std::max(uv.y, 0.0F) * static_cast<float>(skin.height)),
               skin.height - 1);
  const std::size_t at = ((std::size_t{row} * skin.width) + column) * Channels;
  return {skin.pixels[at], skin.pixels[at + 1], skin.pixels[at + 2], skin.pixels[at + 3]};
}

// The first egg's triangles of the model, by their corners.
std::vector<std::array<glm::vec3, 3>> eggTriangles(const assets::ModelData& egg) {
  std::vector<std::array<glm::vec3, 3>> triangles;
  for (const assets::ModelPrimitive& primitive : egg.primitives) {
    const std::span vertices{primitive.vertices};
    for (std::size_t first = 0; first + 2 < primitive.indices.size(); first += 3) {
      const std::array corners{primitive.indices[first], primitive.indices[first + 1],
                               primitive.indices[first + 2]};
      if (std::ranges::any_of(corners, [&](std::uint32_t at) { return at >= vertices.size(); }) ||
          vertices[corners[0]].joints[0] >= EggPieceCount) {
        continue;
      }
      triangles.push_back({vertices[corners[0]].position, vertices[corners[1]].position,
                           vertices[corners[2]].position});
    }
  }
  return triangles;
}

// The egg's sample on the large icon: its colour lit as the drawn icons are.
struct IconSample {
  float depth = std::numeric_limits<float>::lowest();
  std::optional<glm::vec4> colour;
};

class IconCanvas {
public:
  IconCanvas(const EggBounds& bounds, const assets::Image& skin)
      : bounds_(bounds), skin_(skin), scale_(IconEgg * static_cast<float>(IconSamples) /
                                             glm::vec2{bounds.x.size(), bounds.y.size()}),
        samples_(std::size_t{Side} * Side) {}

  void draw(const std::array<glm::vec3, 3>& triangle) {
    std::array<glm::vec2, 3> screen{};
    std::ranges::transform(triangle, screen.begin(),
                           [&](glm::vec3 point) { return onScreen(point); });
    const float area = edge(screen[0], screen[1], screen[2]);
    if (std::abs(area) < std::numeric_limits<float>::epsilon()) {
      return;
    }
    const auto [left, right] = std::ranges::minmax({screen[0].x, screen[1].x, screen[2].x});
    const auto [top, bottom] = std::ranges::minmax({screen[0].y, screen[1].y, screen[2].y});
    for (std::uint32_t row = clampSide(top); row < clampSide(bottom + 1.0F); ++row) {
      for (std::uint32_t column = clampSide(left); column < clampSide(right + 1.0F); ++column) {
        const glm::vec2 centre{static_cast<float>(column) + 0.5F, static_cast<float>(row) + 0.5F};
        const glm::vec3 weights =
            glm::vec3{edge(screen[1], screen[2], centre), edge(screen[2], screen[0], centre),
                      edge(screen[0], screen[1], centre)} /
            area;
        if (weights.x < 0.0F || weights.y < 0.0F || weights.z < 0.0F) {
          continue;
        }
        const glm::vec3 point =
            (triangle[0] * weights.x) + (triangle[1] * weights.y) + (triangle[2] * weights.z);
        plot(samples_[(std::size_t{row} * Side) + column], point);
      }
    }
  }

  [[nodiscard]] assets::Image icon() const {
    assets::Image icon{EggIconSide, EggIconSide,
                       std::vector<std::byte>(std::size_t{EggIconSide} * EggIconSide * Channels)};
    std::vector<bool> drawn(std::size_t{EggIconSide} * EggIconSide);
    for (std::uint32_t row = 0; row < EggIconSide; ++row) {
      for (std::uint32_t column = 0; column < EggIconSide; ++column) {
        const std::optional<glm::vec4> colour = averaged(column, row);
        if (!colour) {
          continue;
        }
        drawn[(std::size_t{row} * EggIconSide) + column] = true;
        setPixel(icon, column, row, *colour);
      }
    }
    outline(icon, drawn);
    return enlarged(icon);
  }

private:
  static constexpr std::uint32_t Side = EggIconSide * IconSamples;

  [[nodiscard]] glm::vec2 onScreen(glm::vec3 point) const {
    const float middle = (bounds_.x.low + bounds_.x.high) / 2.0F;
    return {(static_cast<float>(Side) / 2.0F) + ((point.x - middle) * scale_.x),
            (IconTop * static_cast<float>(IconSamples)) + ((bounds_.y.high - point.y) * scale_.y)};
  }

  static float edge(glm::vec2 from, glm::vec2 to, glm::vec2 point) {
    return ((to.x - from.x) * (point.y - from.y)) - ((to.y - from.y) * (point.x - from.x));
  }

  static std::uint32_t clampSide(float at) {
    return static_cast<std::uint32_t>(std::clamp(at, 0.0F, static_cast<float>(Side)));
  }

  void plot(IconSample& sample, glm::vec3 point) const {
    if (point.z <= sample.depth) {
      return;
    }
    const std::array<std::byte, Channels> painted =
        texel(skin_, {turnOf(point), skinV(point, bounds_.y)});
    if (painted[3] == std::byte{0}) {
      return;
    }
    sample.depth = point.z;
    const float middle = (bounds_.y.low + bounds_.y.high) / 2.0F;
    const glm::vec3 normal =
        glm::normalize(glm::vec3{point.x / bounds_.x.size(), (point.y - middle) / bounds_.y.size(),
                                 point.z / bounds_.x.size()});
    const float light =
        IconAmbient + (IconDiffuse * std::max(glm::dot(normal, glm::normalize(IconLight)), 0.0F));
    sample.colour =
        glm::vec4{static_cast<float>(painted[0]) * light, static_cast<float>(painted[1]) * light,
                  static_cast<float>(painted[2]) * light, EggChannelMax};
  }

  [[nodiscard]] std::optional<glm::vec4> averaged(std::uint32_t column, std::uint32_t row) const {
    glm::vec4 sum{0.0F};
    std::uint32_t hits = 0;
    for (std::uint32_t y = 0; y < IconSamples; ++y) {
      for (std::uint32_t x = 0; x < IconSamples; ++x) {
        const std::size_t at =
            (std::size_t{(row * IconSamples) + y} * Side) + (column * IconSamples) + x;
        if (samples_[at].colour) {
          sum += *samples_[at].colour;
          ++hits;
        }
      }
    }
    if (hits * 2 < IconSamples * IconSamples) {
      return std::nullopt;
    }
    return sum / static_cast<float>(hits);
  }

  static void setPixel(assets::Image& image, std::uint32_t column, std::uint32_t row,
                       glm::vec4 colour) {
    const std::size_t at = ((std::size_t{row} * image.width) + column) * Channels;
    for (std::size_t channel = 0; channel < Channels; ++channel) {
      image.pixels[at + channel] = static_cast<std::byte>(std::lround(
          std::clamp(colour[static_cast<glm::length_t>(channel)], 0.0F, EggChannelMax)));
    }
  }

  static assets::Image enlarged(const assets::Image& icon) {
    const std::uint32_t side = icon.width * EggIconTexel;
    assets::Image large{side, side, std::vector<std::byte>(std::size_t{side} * side * Channels)};
    for (std::uint32_t row = 0; row < side; ++row) {
      for (std::uint32_t column = 0; column < side; ++column) {
        const std::size_t from =
            ((std::size_t{row / EggIconTexel} * icon.width) + (column / EggIconTexel)) * Channels;
        std::ranges::copy_n(
            icon.pixels.begin() + static_cast<std::ptrdiff_t>(from), Channels,
            large.pixels.begin() +
                static_cast<std::ptrdiff_t>(((std::size_t{row} * side) + column) * Channels));
      }
    }
    return large;
  }

  // The drawn icons' black line round the egg, on the pixels next to it.
  static void outline(assets::Image& icon, const std::vector<bool>& drawn) {
    constexpr auto Size = static_cast<std::int64_t>(EggIconSide);
    const auto isDrawn = [&](std::int64_t column, std::int64_t row) {
      return column >= 0 && row >= 0 && column < Size && row < Size &&
             drawn[static_cast<std::size_t>((row * Size) + column)];
    };
    for (std::int64_t row = 0; row < Size; ++row) {
      for (std::int64_t column = 0; column < Size; ++column) {
        if (!isDrawn(column, row) && (isDrawn(column - 1, row) || isDrawn(column + 1, row) ||
                                      isDrawn(column, row - 1) || isDrawn(column, row + 1))) {
          setPixel(icon, static_cast<std::uint32_t>(column), static_cast<std::uint32_t>(row),
                   glm::vec4{0.0F, 0.0F, 0.0F, EggChannelMax});
        }
      }
    }
  }

  EggBounds bounds_;
  const assets::Image& skin_;
  glm::vec2 scale_;
  std::vector<IconSample> samples_;
};

} // namespace

std::vector<std::vector<BodyFace>> skinEggPieces(std::span<const std::vector<BodyFace>> objects,
                                                 rhi::TextureId skin) {
  const std::span pieces = objects.first(std::min(objects.size(), EggPieceCount));
  Range height;
  for (const std::vector<BodyFace>& piece : pieces) {
    for (const BodyFace& face : piece) {
      for (std::size_t corner = 0; corner < face.count; ++corner) {
        height.add(face.corners[corner].y);
      }
    }
  }
  std::vector<std::vector<BodyFace>> skinned{pieces.begin(), pieces.end()};
  for (std::vector<BodyFace>& piece : skinned) {
    for (BodyFace& face : piece) {
      const std::array<float, 4> turns = faceTurns(face);
      for (std::size_t corner = 0; corner < face.count; ++corner) {
        face.uvs[corner] = {turns[corner], skinV(face.corners[corner], height)};
      }
      face.texture = skin;
    }
  }
  return skinned;
}

assets::Image paintEggIcon(const assets::ModelData& egg, const assets::Image& skin) {
  const std::vector<std::array<glm::vec3, 3>> triangles = eggTriangles(egg);
  EggBounds bounds;
  for (const auto& triangle : triangles) {
    for (const glm::vec3& corner : triangle) {
      bounds.x.add(corner.x);
      bounds.y.add(corner.y);
    }
  }
  IconCanvas canvas{bounds, skin};
  for (const auto& triangle : triangles) {
    canvas.draw(triangle);
  }
  return canvas.icon();
}

} // namespace dwe::app
