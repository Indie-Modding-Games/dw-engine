#pragma once

#include <RenderSceneryUpscale.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <thread>
#include <vector>

namespace dwe::render {

// Guidance channels after the image's own.
inline constexpr std::uint32_t GuidanceChannels = 3;
// Rows below which the work is not split among threads.
inline constexpr std::uint32_t RowsPerThread = 64;

// The image with its guidance appended to each pixel, and the classes.
struct Work {
  std::uint32_t width = 0;
  std::uint32_t height = 0;
  // Values per pixel: the image's, then the three of the guidance.
  std::uint32_t stride = 0;
  std::uint32_t channels = 0;
  std::vector<float> values;
  std::vector<std::uint8_t> classes;

  // The index of the pixel (x, y), clamped to the image.
  [[nodiscard]] std::size_t clampedIndex(std::int64_t x, std::int64_t y) const {
    const auto cx = static_cast<std::size_t>(std::clamp<std::int64_t>(x, 0, width - 1));
    const auto cy = static_cast<std::size_t>(std::clamp<std::int64_t>(y, 0, height - 1));
    return cy * width + cx;
  }
  [[nodiscard]] const float* at(std::int64_t x, std::int64_t y) const {
    return values.data() + clampedIndex(x, y) * stride;
  }
  [[nodiscard]] float* atMutable(std::uint32_t x, std::uint32_t y) {
    return values.data() + ((static_cast<std::size_t>(y) * width) + x) * stride;
  }
  [[nodiscard]] std::uint8_t classAt(std::int64_t x, std::int64_t y) const {
    return classes[clampedIndex(x, y)];
  }
  [[nodiscard]] float guideDistance(const float* a, const float* b) const {
    const float* ga = a + channels;
    const float* gb = b + channels;
    return std::abs(ga[0] - gb[0]) + (0.5F * (std::abs(ga[1] - gb[1]) + std::abs(ga[2] - gb[2])));
  }
};

// Runs body(firstRow, endRow) over [0, rows) on a few threads.
template <typename Body>
void forRows(std::uint32_t rows, Body&& body) {
  const std::uint32_t hardware = std::max(1U, std::thread::hardware_concurrency());
  const std::uint32_t threads = std::clamp(rows / RowsPerThread, 1U, std::min(hardware, 8U));
  if (threads <= 1) {
    body(0U, rows);
    return;
  }
  std::vector<std::jthread> workers;
  workers.reserve(threads);
  for (std::uint32_t thread = 0; thread < threads; ++thread) {
    const std::uint32_t first = rows * thread / threads;
    const std::uint32_t end = rows * (thread + 1) / threads;
    workers.emplace_back([&body, first, end] { body(first, end); });
  }
}

// The image and its guidance as one Work, and back.
Work workOf(const FloatImage& image, const UpscaleGuide& guide);
Doubled split(Work&& work);

} // namespace dwe::render
