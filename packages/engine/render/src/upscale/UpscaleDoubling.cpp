#include <upscale/UpscaleDoubling.hpp>

#include <array>
#include <cstring>
#include <utility>

namespace dwe::render {

namespace {

// How much stronger the change across one direction must be than across the other for the
// interpolation to follow only the other one (directional cubic convolution's 115 %).
constexpr float DirectionRatio = 1.15F;
// The exponent of the blend between both directions where neither dominates: the direction that
// changes less weighs (1 + d)^-Exponent.
constexpr float BlendExponent = 5.0F;

// The cubic convolution weights at distances 1.5, 0.5, 0.5 and 1.5: (-1, 9, 9, -1) / 16.
constexpr std::array<float, 4> CubicWeights{-1.0F / 16.0F, 9.0F / 16.0F, 9.0F / 16.0F,
                                            -1.0F / 16.0F};

// Four taps along one direction, nearest two in the middle, and the class they agree on.
struct Taps {
  std::array<const float*, 4> values;
  std::array<std::uint8_t, 4> classes;
};

// The cubic interpolation of the taps into out, clamped to the middle two (no ringing). Outer taps
// of another class than their middle neighbour are replaced by it; middle taps of different
// classes do not mix (the first one is taken). Returns the class of the result.
std::uint8_t interpolate(const Taps& taps, std::uint32_t stride, float* out) {
  if (taps.classes[1] != taps.classes[2]) {
    std::memcpy(out, taps.values[1], stride * sizeof(float));
    return taps.classes[1];
  }
  const float* first = taps.classes[0] == taps.classes[1] ? taps.values[0] : taps.values[1];
  const float* last = taps.classes[3] == taps.classes[2] ? taps.values[3] : taps.values[2];
  for (std::uint32_t channel = 0; channel < stride; ++channel) {
    const float b = taps.values[1][channel];
    const float c = taps.values[2][channel];
    const float value = (CubicWeights[0] * first[channel]) + (CubicWeights[1] * b) +
                        (CubicWeights[2] * c) + (CubicWeights[3] * last[channel]);
    out[channel] = std::clamp(value, std::min(b, c), std::max(b, c));
  }
  return taps.classes[1];
}

// One new pixel from two candidate directions and how much the image changes across each (a large
// change across a direction means an edge along the other one).
std::uint8_t directional(const Taps& one, const Taps& two, float changeOne, float changeTwo,
                         std::uint32_t stride, float* out, std::vector<float>& scratch) {
  if ((1.0F + changeOne) > DirectionRatio * (1.0F + changeTwo)) {
    return interpolate(two, stride, out);
  }
  if ((1.0F + changeTwo) > DirectionRatio * (1.0F + changeOne)) {
    return interpolate(one, stride, out);
  }
  scratch.resize(stride);
  const std::uint8_t kind = interpolate(one, stride, out);
  if (interpolate(two, stride, scratch.data()) != kind) {
    return kind;
  }
  // Scaled down so the powers stay in range; only their ratio matters.
  const float weightOne = 1.0F / (1.0F + std::pow(changeOne / 16.0F, BlendExponent));
  const float weightTwo = 1.0F / (1.0F + std::pow(changeTwo / 16.0F, BlendExponent));
  const float total = weightOne + weightTwo;
  for (std::uint32_t channel = 0; channel < stride; ++channel) {
    out[channel] = ((weightOne * out[channel]) + (weightTwo * scratch[channel])) / total;
  }
  return kind;
}

// Past an edge a tap steps back by two pixels at a time, so it stays a known pixel (one of the
// first step's) instead of one of the second step's, not made yet.
std::int64_t inside(std::int64_t coordinate, std::uint32_t size) {
  while (coordinate < 0) {
    coordinate += 2;
  }
  while (coordinate >= static_cast<std::int64_t>(size)) {
    coordinate -= 2;
  }
  return coordinate;
}

// The two steps of a doubling, writing their pixels into the result.
class Doubler {
public:
  explicit Doubler(const Work& source) : source_(&source) {
    result_.width = source.width * 2;
    result_.height = source.height * 2;
    result_.stride = source.stride;
    result_.channels = source.channels;
    result_.values.assign(static_cast<std::size_t>(result_.width) * result_.height * result_.stride,
                          0.0F);
    result_.classes.assign(static_cast<std::size_t>(result_.width) * result_.height, 0);
  }

  // The source's texel (x, y) at the even pixel, and the diagonal centre after it.
  void diagonalStep(std::uint32_t x, std::uint32_t y, std::vector<float>& scratch);
  // The pixel (u, v) between two source texels of a row or a column, from the known pixels around.
  void lineStep(std::uint32_t u, std::uint32_t v, std::vector<float>& scratch);
  Work take() { return std::move(result_); }
  [[nodiscard]] std::uint32_t width() const { return result_.width; }
  [[nodiscard]] std::uint32_t height() const { return result_.height; }

private:
  void settle(std::uint32_t u, std::uint32_t v, std::uint8_t kind);
  [[nodiscard]] Taps diagonalTaps(std::int64_t x0, std::int64_t y0, std::int64_t dx,
                                  std::int64_t dy) const;
  // Along (du, dv) through (u, v): three steps on the pixel's own line, two on each neighbouring
  // one.
  [[nodiscard]] float lineChange(std::int64_t u, std::int64_t v, std::int64_t du,
                                 std::int64_t dv) const;
  [[nodiscard]] Taps lineTaps(std::int64_t u, std::int64_t v, std::int64_t du,
                              std::int64_t dv) const;
  [[nodiscard]] const float* known(std::int64_t u, std::int64_t v) const {
    return result_.at(inside(u, result_.width), inside(v, result_.height));
  }
  [[nodiscard]] std::size_t classIndex(std::uint32_t x, std::uint32_t y) const {
    return (static_cast<std::size_t>(y) * result_.width) + x;
  }

  const Work* source_;
  Work result_;
};

// A new pixel's class is the one of the source texel up and to the left of it (u / 2, v / 2), as
// the GPU's nearest texel and upscaleScenery's alpha take it: where two classes meet and the
// interpolation took the other one, the pixel is that texel's.
void Doubler::settle(std::uint32_t u, std::uint32_t v, std::uint8_t kind) {
  const std::uint8_t own = source_->classAt(u / 2, v / 2);
  if (kind != own) {
    std::memcpy(result_.atMutable(u, v), source_->at(u / 2, v / 2), result_.stride * sizeof(float));
  }
  result_.classes[classIndex(u, v)] = own;
}

Taps Doubler::diagonalTaps(std::int64_t x0, std::int64_t y0, std::int64_t dx,
                           std::int64_t dy) const {
  Taps taps{};
  for (std::size_t k = 0; k < taps.values.size(); ++k) {
    const auto step = static_cast<std::int64_t>(k);
    taps.values[k] = source_->at(x0 + (step * dx), y0 + (step * dy));
    taps.classes[k] = source_->classAt(x0 + (step * dx), y0 + (step * dy));
  }
  return taps;
}

void Doubler::diagonalStep(std::uint32_t x, std::uint32_t y, std::vector<float>& scratch) {
  const Work& source = *source_;
  std::memcpy(result_.atMutable(2 * x, 2 * y), source.at(x, y), source.stride * sizeof(float));
  result_.classes[classIndex(2 * x, 2 * y)] = source.classAt(x, y);

  const std::int64_t ix = x;
  const std::int64_t iy = y;
  // Change across the "/" diagonal and across the "\" one, over the 4 x 4 texels around.
  float slash = 0.0F;
  float backslash = 0.0F;
  for (std::int64_t i = ix - 1; i <= ix + 1; ++i) {
    for (std::int64_t j = iy; j <= iy + 2; ++j) {
      slash += source.guideDistance(source.at(i, j), source.at(i + 1, j - 1));
    }
    for (std::int64_t j = iy - 1; j <= iy + 1; ++j) {
      backslash += source.guideDistance(source.at(i, j), source.at(i + 1, j + 1));
    }
  }
  const Taps alongSlash = diagonalTaps(ix + 2, iy - 1, -1, 1);
  const Taps alongBackslash = diagonalTaps(ix - 1, iy - 1, 1, 1);
  settle((2 * x) + 1, (2 * y) + 1,
         directional(alongSlash, alongBackslash, slash, backslash, source.stride,
                     result_.atMutable((2 * x) + 1, (2 * y) + 1), scratch));
}

float Doubler::lineChange(std::int64_t u, std::int64_t v, std::int64_t du, std::int64_t dv) const {
  const std::int64_t pu = dv;
  const std::int64_t pv = du;
  float sum = 0.0F;
  for (std::int64_t k = -3; k <= 1; k += 2) {
    sum += result_.guideDistance(known(u + (k * du), v + (k * dv)),
                                 known(u + ((k + 2) * du), v + ((k + 2) * dv)));
  }
  for (const std::int64_t side : {-1, 1}) {
    for (std::int64_t k = -2; k <= 0; k += 2) {
      sum += result_.guideDistance(
          known(u + (side * pu) + (k * du), v + (side * pv) + (k * dv)),
          known(u + (side * pu) + ((k + 2) * du), v + (side * pv) + ((k + 2) * dv)));
    }
  }
  return sum;
}

Taps Doubler::lineTaps(std::int64_t u, std::int64_t v, std::int64_t du, std::int64_t dv) const {
  Taps line{};
  for (std::int64_t k = 0; k < 4; ++k) {
    const std::int64_t offset = (2 * k) - 3;
    const std::int64_t tu = inside(u + (offset * du), result_.width);
    const std::int64_t tv = inside(v + (offset * dv), result_.height);
    line.values[static_cast<std::size_t>(k)] = result_.at(tu, tv);
    line.classes[static_cast<std::size_t>(k)] = result_.classAt(tu, tv);
  }
  return line;
}

void Doubler::lineStep(std::uint32_t u, std::uint32_t v, std::vector<float>& scratch) {
  const std::int64_t iu = u;
  const std::int64_t iv = v;
  settle(u, v,
         directional(lineTaps(iu, iv, 1, 0), lineTaps(iu, iv, 0, 1), lineChange(iu, iv, 1, 0),
                     lineChange(iu, iv, 0, 1), result_.stride, result_.atMutable(u, v), scratch));
}

} // namespace

Work doubled(const Work& source) {
  Doubler doubler{source};
  forRows(source.height, [&](std::uint32_t firstRow, std::uint32_t endRow) {
    std::vector<float> scratch;
    for (std::uint32_t y = firstRow; y < endRow; ++y) {
      for (std::uint32_t x = 0; x < source.width; ++x) {
        doubler.diagonalStep(x, y, scratch);
      }
    }
  });
  forRows(doubler.height(), [&](std::uint32_t firstRow, std::uint32_t endRow) {
    std::vector<float> scratch;
    for (std::uint32_t v = firstRow; v < endRow; ++v) {
      for (std::uint32_t u = (v + 1) % 2; u < doubler.width(); u += 2) {
        doubler.lineStep(u, v, scratch);
      }
    }
  });
  return doubler.take();
}

} // namespace dwe::render
