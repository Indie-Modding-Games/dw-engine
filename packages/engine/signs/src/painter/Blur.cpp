#include "Blur.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

namespace dwe::signs::painter {

namespace {

float& valueAt(Coverage& coverage, std::int32_t x, std::int32_t y) {
  return coverage.values[(static_cast<std::size_t>(y) * static_cast<std::size_t>(coverage.width)) +
                         static_cast<std::size_t>(x)];
}

// The largest coverage around a pixel: its 3x3 square, or the cross of its four sides.
float neighbourhoodMax(const Coverage& coverage, std::int32_t x, std::int32_t y, bool square) {
  float value = coverage.at(x, y);
  for (std::int32_t dy = -1; dy <= 1; ++dy) {
    for (std::int32_t dx = -1; dx <= 1; ++dx) {
      if (!square && dx != 0 && dy != 0) {
        continue;
      }
      value = std::max(value, coverage.at(x + dx, y + dy));
    }
  }
  return value;
}

Coverage dilateOnce(const Coverage& current, bool square) {
  Coverage next = current;
  for (std::int32_t y = 0; y < current.height; ++y) {
    for (std::int32_t x = 0; x < current.width; ++x) {
      valueAt(next, x, y) = neighbourhoodMax(current, x, y, square);
    }
  }
  return next;
}

// One box blur of `radius` along rows (horizontal) or columns, a running sum per line.
Coverage boxPass(const Coverage& current, std::int32_t radius, bool horizontal) {
  Coverage next = current;
  const std::int32_t length = horizontal ? current.width : current.height;
  const std::int32_t lines = horizontal ? current.height : current.width;
  const auto span = static_cast<float>((2 * radius) + 1);
  for (std::int32_t line = 0; line < lines; ++line) {
    const auto read = [&](std::int32_t along) {
      return horizontal ? current.at(along, line) : current.at(line, along);
    };
    float sum = 0.0F;
    for (std::int32_t along = -radius; along <= radius; ++along) {
      sum += read(along);
    }
    for (std::int32_t along = 0; along < length; ++along) {
      valueAt(next, horizontal ? along : line, horizontal ? line : along) = sum / span;
      sum += read(along + radius + 1) - read(along - radius);
    }
  }
  return next;
}

} // namespace

Coverage dilate(const Coverage& source, std::int32_t radius) {
  Coverage current = source;
  for (std::int32_t step = 0; step < radius; ++step) {
    current = dilateOnce(current, step % 2 == 1);
  }
  return current;
}

Coverage blur(const Coverage& source, std::int32_t radius) {
  if (radius <= 0) {
    return source;
  }
  Coverage current = source;
  for (int round = 0; round < 3; ++round) {
    current = boxPass(current, radius, true);
    current = boxPass(current, radius, false);
  }
  return current;
}

float sample(const Coverage& coverage, float x, float y) {
  const float left = std::floor(x - 0.5F);
  const float top = std::floor(y - 0.5F);
  const float fx = x - 0.5F - left;
  const float fy = y - 0.5F - top;
  const auto ix = static_cast<std::int32_t>(left);
  const auto iy = static_cast<std::int32_t>(top);
  const float upper = std::lerp(coverage.at(ix, iy), coverage.at(ix + 1, iy), fx);
  const float lower = std::lerp(coverage.at(ix, iy + 1), coverage.at(ix + 1, iy + 1), fx);
  return std::lerp(upper, lower, fy);
}

} // namespace dwe::signs::painter
