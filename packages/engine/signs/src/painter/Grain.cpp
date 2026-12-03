#include "Grain.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace dwe::signs::painter {

namespace {

// A diffuse clear copies the board's grain only when it has this many board pixels to take it from.
constexpr std::size_t GrainMinimumBoard = 16;
// How much of the board's grain the fill takes: a little less than all reads as the same board.
constexpr float GrainAmount = 0.7F;

using Pixel = std::pair<std::int32_t, std::int32_t>;

// The board pixel whose grain a filled pixel takes.
std::size_t pickedBoard(std::int32_t x, std::int32_t y, std::size_t boardSize) {
  std::uint32_t hash =
      (static_cast<std::uint32_t>(x) * 73856093U) ^ (static_cast<std::uint32_t>(y) * 19349663U);
  hash ^= hash >> 13U;
  hash *= 0x5bd1e995U;
  hash ^= hash >> 15U;
  return hash % boardSize;
}

Color grained(const Color& base, const Color& sample, const Color& mean) {
  const auto channel = [](float value) { return std::clamp(value, 0.0F, 255.0F); };
  return {.red = channel(base.red + (GrainAmount * (sample.red - mean.red))),
          .green = channel(base.green + (GrainAmount * (sample.green - mean.green))),
          .blue = channel(base.blue + (GrainAmount * (sample.blue - mean.blue)))};
}

} // namespace

void addGrain(Canvas& canvas, const PixelRect& rect, const std::vector<bool>& area,
              const std::vector<bool>& removed, float tolerance) {
  std::vector<Pixel> board;
  Color mean{};
  forEachPixel(rect, [&](std::int32_t x, std::int32_t y) {
    const std::size_t at = slotIn(rect, x, y);
    if (area[at] && !removed[at]) {
      board.emplace_back(x, y);
      mean = mean + canvas.at(x, y);
    }
  });
  if (board.size() < GrainMinimumBoard) {
    return;
  }
  mean = mean / static_cast<float>(board.size());
  std::vector<std::pair<std::size_t, Color>> changes;
  forEachPixel(rect, [&](std::int32_t x, std::int32_t y) {
    const std::size_t at = slotIn(rect, x, y);
    if (!removed[at]) {
      return;
    }
    const auto [sx, sy] = board[pickedBoard(x, y, board.size())];
    const Color sample = canvas.at(sx, sy);
    if (distance(sample, mean) > tolerance) {
      return;
    }
    changes.emplace_back(at, grained(canvas.at(x, y), sample, mean));
  });
  for (const auto& [at, color] : changes) {
    canvas.set(rect.x + static_cast<std::int32_t>(at % static_cast<std::size_t>(rect.width)),
               rect.y + static_cast<std::int32_t>(at / static_cast<std::size_t>(rect.width)),
               color);
  }
}

} // namespace dwe::signs::painter
