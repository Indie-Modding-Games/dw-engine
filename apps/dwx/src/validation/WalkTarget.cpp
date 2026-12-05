#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

#include "validate.hpp"

namespace dwe::dwx {

namespace {

constexpr std::int32_t CellUnits = 100;
constexpr std::int32_t WalkStep = 20;
constexpr std::int32_t RunStep = 50;

std::int32_t cellOf(std::int32_t value, bool alongZ) {
  const std::int32_t whole = value / CellUnits;
  return alongZ ? 50 - whole - (value > 0 ? 1 : 0) : whole + 50 - (value < 0 ? 1 : 0);
}

std::pair<std::int32_t, std::int32_t> cellSpan(std::int32_t value, bool alongZ) {
  const std::int32_t cell = cellOf(value, alongZ);
  std::int32_t low = value;
  std::int32_t high = value;
  while (cellOf(low - 1, alongZ) == cell) {
    --low;
  }
  while (cellOf(high + 1, alongZ) == cell) {
    ++high;
  }
  return {low, high};
}

std::int32_t spanCentre(std::pair<std::int32_t, std::int32_t> span) {
  return static_cast<std::int32_t>(
             std::lround(static_cast<double>(span.first + span.second) / (2.0 * 50.0))) *
         50;
}

} // namespace

std::optional<WalkTargetMargin> walkTargetTooClose(std::int32_t x, std::int32_t z, bool running) {
  const std::int32_t needed = (running ? RunStep : WalkStep) / 2 + 1;
  const auto spanX = cellSpan(x, false);
  const auto spanZ = cellSpan(z, true);
  const std::int32_t margin =
      std::min({x - spanX.first, spanX.second - x, z - spanZ.first, spanZ.second - z});
  if (margin >= needed) {
    return std::nullopt;
  }
  return WalkTargetMargin{.margin = margin,
                          .needed = needed,
                          .centreX = spanCentre(spanX),
                          .centreZ = spanCentre(spanZ)};
}

} // namespace dwe::dwx
