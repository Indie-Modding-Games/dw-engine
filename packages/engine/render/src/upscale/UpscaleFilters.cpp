#include <upscale/UpscaleFilters.hpp>

#include <array>

namespace dwe::render {

namespace {

constexpr std::array<std::array<int, 2>, 4> Cross{{{0, -1}, {-1, 0}, {1, 0}, {0, 1}}};

// Whether the texel (nx, ny) joins the mean around `centre`: inside the image, of its class and
// close enough.
bool joinsMean(const Work& source, const float* centre, std::int64_t nx, std::int64_t ny,
               std::uint8_t kind, float limit) {
  if (nx < 0 || ny < 0 || nx >= source.width || ny >= source.height) {
    return false;
  }
  return source.classAt(nx, ny) == kind && source.guideDistance(centre, source.at(nx, ny)) <= limit;
}

void deditherTexel(const Work& source, std::uint32_t x, std::uint32_t y, float limit,
                   std::vector<float>& sum, float* out) {
  const float* centre = source.at(x, y);
  const std::uint8_t kind = source.classAt(x, y);
  std::ranges::fill(sum, 0.0F);
  float total = 0.0F;
  for (int dy = -1; dy <= 1; ++dy) {
    for (int dx = -1; dx <= 1; ++dx) {
      const std::int64_t nx = static_cast<std::int64_t>(x) + dx;
      const std::int64_t ny = static_cast<std::int64_t>(y) + dy;
      if (!joinsMean(source, centre, nx, ny, kind, limit)) {
        continue;
      }
      const float* other = source.at(nx, ny);
      const float weight = static_cast<float>((2 - std::abs(dx)) * (2 - std::abs(dy)));
      for (std::uint32_t channel = 0; channel < source.stride; ++channel) {
        sum[channel] += weight * other[channel];
      }
      total += weight;
    }
  }
  for (std::uint32_t channel = 0; channel < source.stride; ++channel) {
    out[channel] = sum[channel] / total;
  }
}

// The four neighbours of a texel the sharpen weighs (itself for those of another class), and the
// darkest and brightest luma among them and it, 0 to 1.
struct Neighbours {
  std::array<const float*, 4> around{};
  float low = 0.0F;
  float high = 0.0F;
};

Neighbours neighboursOf(const Work& source, std::uint32_t x, std::uint32_t y, const float* centre) {
  const std::uint8_t kind = source.classAt(x, y);
  Neighbours result;
  result.low = centre[source.channels] / 255.0F;
  result.high = result.low;
  for (std::size_t side = 0; side < Cross.size(); ++side) {
    const std::int64_t nx = static_cast<std::int64_t>(x) + Cross[side][0];
    const std::int64_t ny = static_cast<std::int64_t>(y) + Cross[side][1];
    result.around[side] = source.classAt(nx, ny) == kind ? source.at(nx, ny) : centre;
    const float luma = result.around[side][source.channels] / 255.0F;
    result.low = std::min(result.low, luma);
    result.high = std::max(result.high, luma);
  }
  return result;
}

// How much of the change is kept: all of it unless the luma would leave the range of its
// neighbours (a halo); then only what reaches the range's end.
float keptChange(float luma, float change, const Neighbours& neighbours) {
  if (change > 0.0F && luma + change > neighbours.high * 255.0F) {
    return std::max(0.0F, (neighbours.high * 255.0F) - luma) / change;
  }
  if (change < 0.0F && luma + change < neighbours.low * 255.0F) {
    return std::min(0.0F, (neighbours.low * 255.0F) - luma) / change;
  }
  return 1.0F;
}

void sharpenTexel(const Work& source, std::uint32_t x, std::uint32_t y, float peak, float* out) {
  const float* centre = source.at(x, y);
  if (source.classAt(x, y) == 0) {
    return;
  }
  const Neighbours neighbours = neighboursOf(source, x, y, centre);
  if (neighbours.high <= 0.0F) {
    return;
  }
  const float amount = std::sqrt(
      std::clamp(std::min(neighbours.low, 1.0F - neighbours.high) / neighbours.high, 0.0F, 1.0F));
  const float weight = amount * peak;
  const float total = 1.0F + (4.0F * weight);
  const auto sharpened = [&](std::uint32_t channel) {
    float sum = centre[channel];
    for (const float* other : neighbours.around) {
      sum += weight * other[channel];
    }
    return sum / total;
  };
  const float luma = centre[source.channels];
  const float keep = keptChange(luma, sharpened(source.channels) - luma, neighbours);
  for (std::uint32_t channel = 0; channel < source.stride; ++channel) {
    out[channel] = centre[channel] + (keep * (sharpened(channel) - centre[channel]));
  }
}

} // namespace

void dedither(Work& work, float limit) {
  const Work source = work;
  forRows(work.height, [&](std::uint32_t firstRow, std::uint32_t endRow) {
    std::vector<float> sum(work.stride);
    for (std::uint32_t y = firstRow; y < endRow; ++y) {
      for (std::uint32_t x = 0; x < work.width; ++x) {
        deditherTexel(source, x, y, limit, sum, work.atMutable(x, y));
      }
    }
  });
}

void sharpen(Work& work, float strength) {
  const Work source = work;
  // The neighbours' weight at full amount: 0 to -1/5 (contrast-adaptive sharpening's strongest).
  const float peak = -0.2F * std::clamp(strength, 0.0F, 1.0F);
  forRows(work.height, [&](std::uint32_t firstRow, std::uint32_t endRow) {
    for (std::uint32_t y = firstRow; y < endRow; ++y) {
      for (std::uint32_t x = 0; x < work.width; ++x) {
        sharpenTexel(source, x, y, peak, work.atMutable(x, y));
      }
    }
  });
}

} // namespace dwe::render
