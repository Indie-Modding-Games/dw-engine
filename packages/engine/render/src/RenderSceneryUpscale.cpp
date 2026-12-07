#include <RenderSceneryUpscale.hpp>

#include <upscale/UpscaleDoubling.hpp>
#include <upscale/UpscaleFilters.hpp>
#include <upscale/UpscaleWork.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <optional>
#include <utility>

namespace dwe::render {

namespace {

std::array<float, 3> yuv(float red, float green, float blue) {
  const float luma = (0.299F * red) + (0.587F * green) + (0.114F * blue);
  return {luma, 0.564F * (blue - luma), 0.713F * (red - luma)};
}

std::uint8_t toByte(float value) {
  return static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0F, 255.0F)));
}

// An RGBA image's texels and which of them are drawn (or filled already).
struct TexelGrid {
  std::span<assets::PaletteColor> colours;
  std::uint32_t width = 0;
  std::uint32_t height = 0;

  // Transparent texels take the mean colour of their drawn neighbours, a ring at a time, so the
  // interpolation brings no black in from them.
  void fillTransparent() const {
    std::vector<bool> filled(colours.size());
    std::size_t missing = 0;
    for (std::size_t texel = 0; texel < colours.size(); ++texel) {
      filled[texel] = colours[texel].alpha != 0;
      missing += filled[texel] ? 0 : 1;
    }
    for (int ring = 0; ring < 8 && missing > 0 && missing < colours.size(); ++ring) {
      missing -= fillRing(filled);
    }
  }

  // Fills the transparent texels next to drawn ones; returns how many.
  std::size_t fillRing(std::vector<bool>& filled) const {
    std::vector<bool> next = filled;
    std::size_t count = 0;
    for (std::uint32_t y = 0; y < height; ++y) {
      for (std::uint32_t x = 0; x < width; ++x) {
        const std::size_t texel = (static_cast<std::size_t>(y) * width) + x;
        if (filled[texel] || !fillTexel(filled, x, y)) {
          continue;
        }
        next[texel] = true;
        ++count;
      }
    }
    filled = std::move(next);
    return count;
  }

  // Gives the texel the mean colour of its filled neighbours; false when it has none.
  bool fillTexel(const std::vector<bool>& filled, std::uint32_t x, std::uint32_t y) const {
    std::array<int, 3> sum{};
    int found = 0;
    for (int dy = -1; dy <= 1; ++dy) {
      for (int dx = -1; dx <= 1; ++dx) {
        const std::optional<std::size_t> other = filledAt(filled, x, y, dx, dy);
        if (!other) {
          continue;
        }
        sum[0] += colours[*other].red;
        sum[1] += colours[*other].green;
        sum[2] += colours[*other].blue;
        ++found;
      }
    }
    if (found == 0) {
      return false;
    }
    assets::PaletteColor& colour = colours[(static_cast<std::size_t>(y) * width) + x];
    colour.red = static_cast<std::uint8_t>(sum[0] / found);
    colour.green = static_cast<std::uint8_t>(sum[1] / found);
    colour.blue = static_cast<std::uint8_t>(sum[2] / found);
    return true;
  }

  [[nodiscard]] std::optional<std::size_t> filledAt(const std::vector<bool>& filled,
                                                    std::uint32_t x, std::uint32_t y, int dx,
                                                    int dy) const {
    const std::int64_t nx = static_cast<std::int64_t>(x) + dx;
    const std::int64_t ny = static_cast<std::int64_t>(y) + dy;
    if (nx < 0 || ny < 0 || nx >= width || ny >= height) {
      return std::nullopt;
    }
    const std::size_t other = (static_cast<std::size_t>(ny) * width) + static_cast<std::size_t>(nx);
    return filled[other] ? std::optional{other} : std::nullopt;
  }
};

FloatImage floatImageOf(std::span<const assets::PaletteColor> colours, std::uint32_t width,
                        std::uint32_t height) {
  FloatImage image{.width = width, .height = height, .channels = 4, .values = {}};
  image.values.resize(colours.size() * 4);
  for (std::size_t texel = 0; texel < colours.size(); ++texel) {
    float* out = image.values.data() + (texel * 4);
    out[0] = colours[texel].red;
    out[1] = colours[texel].green;
    out[2] = colours[texel].blue;
    out[3] = colours[texel].alpha;
  }
  return image;
}

// The outline is an edge for the guidance: transparent texels guide as black.
std::vector<assets::PaletteColor> outlinedColours(std::span<const assets::PaletteColor> colours) {
  std::vector<assets::PaletteColor> shown(colours.size());
  for (std::size_t texel = 0; texel < colours.size(); ++texel) {
    const assets::PaletteColor colour = colours[texel];
    const float cover = static_cast<float>(colour.alpha) / 255.0F;
    shown[texel] = {.red = toByte(colour.red * cover),
                    .green = toByte(colour.green * cover),
                    .blue = toByte(colour.blue * cover),
                    .alpha = 255};
  }
  return shown;
}

} // namespace

Doubled upscaleDouble(const FloatImage& image, const UpscaleGuide& guide,
                      const UpscaleOptions& options) {
  Work work = workOf(image, guide);
  if (options.dither > 0.0F) {
    dedither(work, options.dither);
  }
  Work result = doubled(work);
  if (options.sharpen > 0.0F) {
    sharpen(result, options.sharpen);
  }
  return split(std::move(result));
}

UpscaleGuide guideFromColors(std::uint32_t width, std::uint32_t height,
                             std::span<const assets::PaletteColor> colors, bool alphaAsClass) {
  UpscaleGuide guide;
  guide.guidance = {.width = width, .height = height, .channels = GuidanceChannels, .values = {}};
  const std::size_t pixels = static_cast<std::size_t>(width) * height;
  guide.guidance.values.resize(pixels * GuidanceChannels);
  guide.classes.resize(pixels);
  for (std::size_t pixel = 0; pixel < pixels; ++pixel) {
    const assets::PaletteColor colour = colors[pixel];
    const auto [luma, blue, red] = yuv(colour.red, colour.green, colour.blue);
    float* out = guide.guidance.values.data() + (pixel * GuidanceChannels);
    out[0] = luma;
    out[1] = blue;
    out[2] = red;
    std::uint8_t kind = 0;
    if (alphaAsClass) {
      kind = colour.alpha == 0 ? 0 : (colour.alpha < 192 ? 1 : 2);
    }
    guide.classes[pixel] = kind;
  }
  return guide;
}

UpscaledScenery sceneryFromReplacement(const assets::MapBackgroundReplacement& replacement) {
  UpscaledScenery scenery{.width = 0,
                          .height = 0,
                          .scale = replacement.scale,
                          .shift = (static_cast<float>(replacement.scale) - 1.0F) / 2.0F,
                          .variants = {}};
  for (const assets::Image& image : replacement.variants) {
    scenery.width = image.width;
    scenery.height = image.height;
    std::vector<assets::PaletteColor>& texels =
        scenery.variants.emplace_back(image.pixels.size() / sizeof(assets::PaletteColor));
    std::memcpy(texels.data(), image.pixels.data(), texels.size() * sizeof(assets::PaletteColor));
  }
  return scenery;
}

UpscaledScenery upscaleScenery(std::uint32_t width, std::uint32_t height,
                               std::span<const std::uint8_t> indices,
                               std::span<const std::vector<assets::PaletteColor>> palettes,
                               const UpscaleOptions& options) {
  UpscaledScenery result{
      .width = width * 2, .height = height * 2, .scale = 2, .shift = 0.0F, .variants = {}};
  const std::size_t pixels = static_cast<std::size_t>(width) * height;
  if (palettes.empty() || indices.size() != pixels || pixels == 0) {
    return {};
  }
  const auto variants = static_cast<std::uint32_t>(palettes.size());
  FloatImage image{.width = width, .height = height, .channels = variants * 3, .values = {}};
  image.values.resize(pixels * image.channels);
  std::vector<assets::PaletteColor> first(pixels);
  for (std::size_t pixel = 0; pixel < pixels; ++pixel) {
    const std::uint8_t index = indices[pixel];
    first[pixel] = palettes[0][index];
    for (std::uint32_t variant = 0; variant < variants; ++variant) {
      const assets::PaletteColor colour = palettes[variant][index];
      float* out = image.values.data() + (pixel * image.channels) + (variant * 3);
      out[0] = colour.red;
      out[1] = colour.green;
      out[2] = colour.blue;
    }
  }
  const Doubled doubled =
      upscaleDouble(image, guideFromColors(width, height, first, true), options);
  result.variants.resize(variants);
  for (std::uint32_t variant = 0; variant < variants; ++variant) {
    std::vector<assets::PaletteColor>& out = result.variants[variant];
    out.resize(static_cast<std::size_t>(result.width) * result.height);
    for (std::uint32_t v = 0; v < result.height; ++v) {
      for (std::uint32_t u = 0; u < result.width; ++u) {
        const float* value = doubled.image.at(u, v) + (variant * 3);
        const std::uint8_t index = indices[(static_cast<std::size_t>(v / 2) * width) + (u / 2)];
        out[(static_cast<std::size_t>(v) * result.width) + u] = {
            .red = toByte(value[0]),
            .green = toByte(value[1]),
            .blue = toByte(value[2]),
            .alpha = palettes[variant][index].alpha};
      }
    }
  }
  return result;
}

std::vector<std::byte> upscaleRgba(std::uint32_t width, std::uint32_t height,
                                   std::span<const std::byte> pixels, std::uint32_t doublings) {
  const std::size_t count = static_cast<std::size_t>(width) * height;
  if (pixels.size() != count * 4 || count == 0) {
    return {pixels.begin(), pixels.end()};
  }
  std::vector<assets::PaletteColor> colours(count);
  std::memcpy(colours.data(), pixels.data(), pixels.size());
  TexelGrid{.colours = colours, .width = width, .height = height}.fillTransparent();
  if (doublings == 0) {
    std::vector<std::byte> filled(pixels.size());
    std::memcpy(filled.data(), colours.data(), filled.size());
    return filled;
  }

  FloatImage image = floatImageOf(colours, width, height);
  UpscaleGuide guide = guideFromColors(width, height, outlinedColours(colours), false);
  for (std::uint32_t step = 0; step < doublings; ++step) {
    Doubled next = upscaleDouble(image, guide, {.dither = 0.0F, .sharpen = 0.0F});
    image = std::move(next.image);
    guide = std::move(next.guide);
  }
  std::vector<std::byte> result(image.values.size());
  for (std::size_t value = 0; value < image.values.size(); ++value) {
    result[value] = static_cast<std::byte>(toByte(image.values[value]));
  }
  return result;
}

} // namespace dwe::render
