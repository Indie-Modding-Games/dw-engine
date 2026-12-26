#include "weather/SoftMist.hpp"

#include <MapImages.hpp>

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace dwe::app {

namespace {

constexpr std::size_t Channels = 4;
// The rows at the top and at the bottom that melt into each other.
constexpr std::size_t SeamRows = 24;
// Air whose weakest colour is this share of its strongest, or less, is smoke of a colour.
constexpr float TintedAir = 0.6F;
constexpr std::array<float, 5> Blur{1.0F / 16.0F, 4.0F / 16.0F, 6.0F / 16.0F, 4.0F / 16.0F,
                                    1.0F / 16.0F};

struct MistLight {
  std::size_t width = 0;
  std::size_t height = 0;
  std::vector<glm::vec3> texels;

  [[nodiscard]] glm::vec3& at(std::size_t x, std::size_t y) { return texels[(y * width) + x]; }
};

struct LightRange {
  glm::vec3 mean{0.0F};
  glm::vec3 top{0.0F};
};

LightRange rangeOf(const MistLight& light) {
  LightRange range;
  for (const glm::vec3& texel : light.texels) {
    range.mean += texel;
    range.top = glm::max(range.top, texel);
  }
  range.mean /= static_cast<float>(light.texels.size());
  return range;
}

// What each texel adds: a transparent one, nothing.
MistLight lightOf(const assets::Image& picture) {
  MistLight light{.width = picture.width, .height = picture.height, .texels = {}};
  light.texels.resize(light.width * light.height);
  for (std::size_t texel = 0; texel < light.texels.size(); ++texel) {
    const std::byte* from = &picture.pixels[texel * Channels];
    if (from[3] != std::byte{0}) {
      light.texels[texel] = {static_cast<float>(from[0]), static_cast<float>(from[1]),
                             static_cast<float>(from[2])};
    }
  }
  return light;
}

void joinRows(MistLight& light) {
  const std::size_t rows = std::min(SeamRows, light.height / 2);
  for (std::size_t row = 0; row < rows; ++row) {
    const float other =
        0.5F * (1.0F - ((static_cast<float>(row) + 0.5F) / static_cast<float>(rows)));
    for (std::size_t x = 0; x < light.width; ++x) {
      glm::vec3& top = light.at(x, row);
      glm::vec3& bottom = light.at(x, light.height - 1 - row);
      const glm::vec3 before = top;
      top = glm::mix(top, bottom, other);
      bottom = glm::mix(bottom, before, other);
    }
  }
}

// Where the texels of a pass of the blur are: `count` in a line, `step` apart.
struct BlurLine {
  std::size_t count = 0;
  std::size_t step = 1;
};

// One line of the blur, round its ends.
void blurLine(const glm::vec3* from, glm::vec3* to, const BlurLine& line) {
  constexpr std::size_t Reach = Blur.size() / 2;
  for (std::size_t at = 0; at < line.count; ++at) {
    glm::vec3 sum{0.0F};
    for (std::size_t tap = 0; tap < Blur.size(); ++tap) {
      std::size_t place = at + tap + line.count - Reach;
      while (place >= line.count) {
        place -= line.count;
      }
      sum += Blur.at(tap) * from[place * line.step];
    }
    to[at * line.step] = sum;
  }
}

void blur(MistLight& light) {
  std::vector<glm::vec3> across(light.texels.size());
  for (std::size_t row = 0; row < light.height; ++row) {
    const std::size_t start = row * light.width;
    blurLine(&light.texels[start], &across[start], {.count = light.width});
  }
  for (std::size_t column = 0; column < light.width; ++column) {
    blurLine(&across[column], &light.texels[column], {.count = light.height, .step = light.width});
  }
}

} // namespace

assets::Image softMist(const assets::Image& picture) {
  for (std::size_t alpha = 3; alpha < picture.pixels.size(); alpha += Channels) {
    if (std::to_integer<std::uint8_t>(picture.pixels[alpha]) > assets::SemiTransparentAlpha) {
      return picture;
    }
  }
  MistLight light = lightOf(picture);
  if (light.texels.empty() || light.width < Blur.size() || light.height < Blur.size()) {
    return picture;
  }
  const LightRange wanted = rangeOf(light);
  joinRows(light);
  blur(light);
  const LightRange now = rangeOf(light);
  const glm::vec3 stretch =
      (wanted.top - wanted.mean) / glm::max(now.top - now.mean, glm::vec3{1.0F});
  assets::Image out = picture;
  for (std::size_t texel = 0; texel < light.texels.size(); ++texel) {
    const glm::vec3 value = glm::clamp(wanted.mean + ((light.texels[texel] - now.mean) * stretch),
                                       glm::vec3{0.0F}, wanted.top);
    std::byte* to = &out.pixels[texel * Channels];
    for (glm::length_t channel = 0; channel < 3; ++channel) {
      to[channel] = static_cast<std::byte>(value[channel] + 0.5F);
    }
    to[3] = std::byte{assets::SemiTransparentAlpha};
  }
  return out;
}

float mistGrey(const assets::Image& picture) {
  const MistLight light = lightOf(picture);
  if (light.texels.empty()) {
    return 0.0F;
  }
  const glm::vec3 mean = rangeOf(light).mean;
  const float most = std::max({mean.r, mean.g, mean.b});
  const float least = std::min({mean.r, mean.g, mean.b});
  return most > 0.0F ? std::clamp((least / most - TintedAir) / (1.0F - TintedAir), 0.0F, 1.0F)
                     : 0.0F;
}

float mistPeak(const assets::Image& picture) {
  const glm::vec3 top = rangeOf(lightOf(picture)).top;
  return std::max({top.r, top.g, top.b}) / 255.0F;
}

} // namespace dwe::app
