#include <RenderFrameCompare.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <vector>

namespace dwe::render {

namespace {

constexpr std::size_t Channels = 3;
constexpr std::size_t BytesPerPixel = 4;
constexpr double ChannelMax = 255.0;
constexpr double LeastDetail = 1e-3;

bool valid(const FrameView& frame) {
  return frame.width >= FrameGridColumns && frame.height >= FrameGridRows &&
         frame.pixels.size() >= std::size_t{frame.width} * frame.height * BytesPerPixel;
}

int channel(const FrameView& frame, std::uint32_t x, std::uint32_t y, std::size_t index) {
  return std::to_integer<int>(
      frame.pixels[((std::size_t{y} * frame.width + x) * BytesPerPixel) + index]);
}

// The mean colour of the pixels [left, right) x [top, bottom), each channel 0 to 1.
std::array<double, Channels> cellMean(const FrameView& frame, std::uint32_t left,
                                      std::uint32_t right, std::uint32_t top,
                                      std::uint32_t bottom) {
  std::array<double, Channels> sum{};
  for (std::uint32_t y = top; y < bottom; ++y) {
    for (std::uint32_t x = left; x < right; ++x) {
      for (std::size_t index = 0; index < Channels; ++index) {
        sum[index] += channel(frame, x, y, index);
      }
    }
  }
  const auto count = static_cast<double>(std::size_t{right - left} * (bottom - top));
  for (double& value : sum) {
    value /= count * ChannelMax;
  }
  return sum;
}

std::vector<std::array<double, Channels>> gridOf(const FrameView& frame) {
  std::vector<std::array<double, Channels>> cells;
  cells.reserve(std::size_t{FrameGridColumns} * FrameGridRows);
  for (std::uint32_t row = 0; row < FrameGridRows; ++row) {
    const std::uint32_t top = row * frame.height / FrameGridRows;
    const std::uint32_t bottom = (row + 1) * frame.height / FrameGridRows;
    for (std::uint32_t column = 0; column < FrameGridColumns; ++column) {
      const std::uint32_t left = column * frame.width / FrameGridColumns;
      const std::uint32_t right = (column + 1) * frame.width / FrameGridColumns;
      cells.push_back(cellMean(frame, left, right, top, bottom));
    }
  }
  return cells;
}

double detailOf(const FrameView& frame) {
  double sum = 0.0;
  std::size_t count = 0;
  for (std::uint32_t y = 0; y + 1 < frame.height; ++y) {
    for (std::uint32_t x = 0; x + 1 < frame.width; ++x) {
      for (std::size_t index = 0; index < Channels; ++index) {
        const int here = channel(frame, x, y, index);
        sum += std::abs(here - channel(frame, x + 1, y, index)) +
               std::abs(here - channel(frame, x, y + 1, index));
        count += 2;
      }
    }
  }
  return count == 0 ? 0.0 : sum / (static_cast<double>(count) * ChannelMax);
}

} // namespace

FrameDifference compareFrames(const FrameView& reference, const FrameView& frame) {
  if (!valid(reference) || !valid(frame)) {
    return {.layout = 1.0, .detail = 0.0};
  }
  const auto from = gridOf(reference);
  const auto to = gridOf(frame);
  double layout = 0.0;
  for (std::size_t cell = 0; cell < from.size(); ++cell) {
    for (std::size_t index = 0; index < Channels; ++index) {
      layout += std::abs(from[cell][index] - to[cell][index]);
    }
  }
  layout /= static_cast<double>(from.size() * Channels);
  return {.layout = layout, .detail = detailOf(frame) / std::max(detailOf(reference), LeastDetail)};
}

bool framesAlike(const FrameDifference& difference, const FrameLimits& limits) {
  return difference.layout <= limits.layout && difference.detail <= limits.detail &&
         difference.detail * limits.detail >= 1.0;
}

} // namespace dwe::render
