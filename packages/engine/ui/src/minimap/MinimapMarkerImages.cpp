#include <UiMinimap.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "minimap/MinimapPixels.hpp"

namespace dwe::ui {
namespace {

// Where a sample of a pixel falls against a shape.
enum class Sample : std::uint8_t { Outside, Outline, Inside };

// How many of a pixel's samples a shape covers, and how many of those are clear of its outline.
struct Coverage {
  int covered = 0;
  int filled = 0;
};

constexpr int MarkerSamples = 4;
constexpr std::uint32_t Edge = 0x101418;

// A pixel's Samples x Samples samples against a shape, each as (u, v) in parts of the image's side
// from its top-left corner.
template <typename Classify>
Coverage coverageOf(std::uint32_t x, std::uint32_t y, std::uint32_t size,
                    const Classify& classify) {
  Coverage coverage;
  for (int sy = 0; sy < MarkerSamples; ++sy) {
    for (int sx = 0; sx < MarkerSamples; ++sx) {
      const float u = (static_cast<float>(x) + ((static_cast<float>(sx) + 0.5F) / MarkerSamples)) /
                      static_cast<float>(size);
      const float v = (static_cast<float>(y) + ((static_cast<float>(sy) + 0.5F) / MarkerSamples)) /
                      static_cast<float>(size);
      const Sample sample = classify(u, v);
      coverage.covered += sample != Sample::Outside ? 1 : 0;
      coverage.filled += sample == Sample::Inside ? 1 : 0;
    }
  }
  return coverage;
}

// The colour is the mix of the white and outline samples; alpha is the coverage.
std::uint32_t shade(Coverage coverage) {
  const float share = static_cast<float>(coverage.filled) / static_cast<float>(coverage.covered);
  auto mix = [share](int shift) {
    const auto edge = static_cast<float>((Edge >> shift) & 0xFFU);
    return static_cast<std::uint32_t>(std::lround((255.0F * share) + (edge * (1.0F - share))));
  };
  const auto alpha =
      static_cast<std::uint32_t>((coverage.covered * 255) / (MarkerSamples * MarkerSamples));
  return (mix(16) << 24U) | (mix(8) << 16U) | (mix(0) << 8U) | alpha;
}

// A white shape with a dark outline filling a square image of side `size`.
template <typename Classify>
assets::Image drawOutlined(std::uint32_t size, const Classify& classify) {
  assets::Image image = blankSquare(size);
  for (std::uint32_t y = 0; y < size; ++y) {
    for (std::uint32_t x = 0; x < size; ++x) {
      const Coverage coverage = coverageOf(x, y, size, classify);
      if (coverage.covered > 0) {
        putPixel(image, x, y, shade(coverage));
      }
    }
  }
  return image;
}

struct MarkerPoint {
  float x;
  float y;
};

// The marker's arrow, with y down, in a unit square.
constexpr std::array<MarkerPoint, 4> Arrow{
    MarkerPoint{.x = 0.50F, .y = 0.04F},
    MarkerPoint{.x = 0.90F, .y = 0.94F},
    MarkerPoint{.x = 0.50F, .y = 0.72F},
    MarkerPoint{.x = 0.10F, .y = 0.94F},
};

// Calls visit with each edge of the arrow: a corner and the one before it.
template <typename Visit>
void forEachArrowEdge(Visit visit) {
  for (std::size_t i = 0, j = Arrow.size() - 1; i < Arrow.size(); j = i++) {
    visit(Arrow.at(i), Arrow.at(j));
  }
}

bool insideMarkerArrow(MarkerPoint p) {
  bool odd = false;
  forEachArrowEdge([&](MarkerPoint a, MarkerPoint b) {
    if ((a.y > p.y) != (b.y > p.y) && p.x < ((b.x - a.x) * (p.y - a.y) / (b.y - a.y)) + a.x) {
      odd = !odd;
    }
  });
  return odd;
}

float distanceToArrowEdge(MarkerPoint p) {
  float best = 1.0F;
  forEachArrowEdge([&](MarkerPoint a, MarkerPoint b) {
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    const float t =
        std::clamp((((p.x - a.x) * dx) + ((p.y - a.y) * dy)) / ((dx * dx) + (dy * dy)), 0.0F, 1.0F);
    best = std::min(best, std::hypot(p.x - (a.x + (t * dx)), p.y - (a.y + (t * dy))));
  });
  return best;
}

// A shape centred in the square: the samples whose `reach` (0 at the centre, measured from it in
// parts of the side) is at most `radius` are covered, and the outer `outline` of them is the ring.
template <typename Reach>
assets::Image drawCentred(std::uint32_t size, float radius, float outline, Reach reach) {
  return drawOutlined(size, [radius, outline, reach](float u, float v) {
    const float distance = reach(u - 0.5F, v - 0.5F);
    if (distance > radius) {
      return Sample::Outside;
    }
    return distance <= radius - outline ? Sample::Inside : Sample::Outline;
  });
}

} // namespace

assets::Image buildMinimapMarker(std::uint32_t size) {
  constexpr float Outline = 0.09F;
  return drawOutlined(size, [](float u, float v) {
    const MarkerPoint p{.x = u, .y = v};
    if (!insideMarkerArrow(p)) {
      return Sample::Outside;
    }
    return distanceToArrowEdge(p) > Outline ? Sample::Inside : Sample::Outline;
  });
}

assets::Image buildMinimapDot(std::uint32_t size) {
  // A disc filling the square.
  constexpr float Radius = 0.46F;
  constexpr float Outline = 0.16F;
  return drawCentred(size, Radius, Outline, [](float px, float py) { return std::hypot(px, py); });
}

assets::Image buildMinimapDiamond(std::uint32_t size) {
  // A square on its corner filling the square: its corners touch the middle of each side.
  constexpr float Radius = 0.48F;
  constexpr float Outline = 0.2F;
  return drawCentred(size, Radius, Outline,
                     [](float px, float py) { return std::abs(px) + std::abs(py); });
}

} // namespace dwe::ui
