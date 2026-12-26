#include <CoreMessage.hpp>
#include <MapFallFoot.hpp>
#include <MapLayerImages.hpp>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <vector>

#include "messages.hpp"

namespace dwe::assets {

namespace {

constexpr std::size_t MaskPixelBytes = 4;
constexpr std::byte Half{0x80};
// The part of a fall's height its ragged end may take: a column that ends higher is behind
// something.
constexpr float RaggedEnd = 0.2F;
// How far under its foot the water has to show, in background pixels.
constexpr float LandsWithin = 10.0F;

std::byte channelAt(const Image& image, glm::ivec2 texel, std::size_t channel) {
  const glm::ivec2 size{image.width, image.height};
  const glm::ivec2 inside = glm::clamp(texel, glm::ivec2{0}, size - 1);
  const auto index = static_cast<std::size_t>((inside.y * size.x) + inside.x);
  return image.pixels[(index * MaskPixelBytes) + channel];
}

// Where each column of a fall ends.
std::vector<glm::vec2> endsOf(const Image& mask, float scale, const MapFlow& fall) {
  const glm::ivec2 size{mask.width, mask.height};
  const glm::ivec2 low = glm::clamp(glm::ivec2{fall.position * scale}, glm::ivec2{0}, size);
  const glm::ivec2 high =
      glm::clamp(glm::ivec2{(fall.position + fall.size) * scale}, glm::ivec2{0}, size);
  std::vector<glm::vec2> ends;
  for (int column = low.x; column < high.x; ++column) {
    int row = high.y;
    while (row > low.y && channelAt(mask, {column, row - 1}, 0) < Half) {
      --row;
    }
    if (row > low.y) {
      ends.push_back(glm::vec2{column, row} / scale);
    }
  }
  return ends;
}

bool waterUnder(const Image& shore, float scale, glm::vec2 foot) {
  for (float under = 0.0F; under <= LandsWithin; under += 1.0F) {
    if (channelAt(shore, glm::ivec2{(foot + glm::vec2{0.0F, under}) * scale}, 3) >= Half) {
      return true;
    }
  }
  return false;
}

// Whether most of a foot has water under it.
bool landsOnWater(const Image& shore, float scale, const FallFoot& foot) {
  constexpr int Looks = 9;
  int wet = 0;
  for (int look = 0; look < Looks; ++look) {
    const float part = (static_cast<float>(look) + 0.5F) / static_cast<float>(Looks);
    wet += waterUnder(shore, scale, glm::mix(foot.left, foot.right, part)) ? 1 : 0;
  }
  return wet * 2 > Looks;
}

} // namespace

std::optional<FallFoot> fallFoot(const Image& mask, float scale, const MapFlow& fall) {
  std::vector<glm::vec2> ends = endsOf(mask, scale, fall);
  if (ends.empty()) {
    return std::nullopt;
  }
  const float lowest = std::ranges::max(ends, {}, &glm::vec2::y).y;
  std::erase_if(ends, [&](glm::vec2 end) { return end.y < lowest - (fall.size.y * RaggedEnd); });
  // The straight line nearest to them all.
  glm::vec2 middle{0.0F};
  for (const glm::vec2 end : ends) {
    middle += end / static_cast<float>(ends.size());
  }
  float across = 0.0F;
  float down = 0.0F;
  for (const glm::vec2 end : ends) {
    const glm::vec2 way = end - middle;
    across += way.x * way.x;
    down += way.x * way.y;
  }
  const float slope = across > 0.0F ? down / across : 0.0F;
  const auto on = [&](float x) { return glm::vec2{x, middle.y + (slope * (x - middle.x))}; };
  return FallFoot{.left = on(ends.front().x), .right = on(ends.back().x + (1.0F / scale))};
}

core::Result<void> checkFallFeet(const MapLayerImages& images) {
  if (!images.layers.flows) {
    return {};
  }
  const auto scaleOf = [&images](const Image& picture) {
    return static_cast<float>(picture.width) / images.mapSize.x;
  };
  const Image& mask = *images.find(images.layers.flows->mask);
  const Image* shore = images.layers.water ? images.find(images.layers.water->shore) : nullptr;
  for (const MapFlow& flow : images.layers.flows->list) {
    const auto foot = flow.whirl ? std::nullopt : fallFoot(mask, scaleOf(mask), flow);
    const bool lands = foot && std::max(foot->left.y, foot->right.y) + 1.0F < images.mapSize.y;
    if (lands && (shore == nullptr || !landsOnWater(*shore, scaleOf(*shore), *foot))) {
      const glm::vec2 middle = (foot->left + foot->right) * 0.5F;
      return core::fail(
          core::formatMessage(messages::LayerFallDry, flow.picture[DayHour], middle.x, middle.y));
    }
  }
  return {};
}

} // namespace dwe::assets
