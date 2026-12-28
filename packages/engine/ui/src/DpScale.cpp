#include <DpScale.hpp>
#include <Ui.hpp>

#include <algorithm>
#include <cmath>

namespace dwe::ui {
namespace {

#ifdef __ANDROID__
constexpr UiFit MenuFit = UiFit::Design;
#else
constexpr UiFit MenuFit = UiFit::Monitor;
#endif

float monitorRatio(int height) {
  const float steps = std::floor(static_cast<float>(height) / MonitorHeight / MonitorStep);
  return std::max(steps * MonitorStep, 1.0F);
}

} // namespace

UiFit menuFit() {
  return MenuFit;
}

float dpRatioFor(int width, int height, float scale, UiFit fit) {
  constexpr float FullDesignAspect = DesignWidth / DesignHeight;
  const float aspect = static_cast<float>(width) / static_cast<float>(std::max(height, 1));
  // 1 from 4:3 up; down to DesignWidth / NarrowestDesignWidth at 1:1 and narrower.
  const float narrow = DesignWidth / NarrowestDesignWidth;
  const float fullness = std::clamp(
      narrow + ((aspect - 1.0F) * (1.0F - narrow) / (FullDesignAspect - 1.0F)), narrow, 1.0F);
  const float design =
      std::min(static_cast<float>(height) / DesignHeight, static_cast<float>(width) / DesignWidth);
  const float full = std::clamp(design * fullness, MinDpRatio, MaxDpRatio);
  return (fit == UiFit::Monitor ? std::min(full, monitorRatio(height)) : full) * scale;
}

std::optional<float> validScale(float scale) {
  if (!std::isfinite(scale)) {
    return std::nullopt;
  }
  return std::clamp(scale, Ui::MinScale, Ui::MaxScale);
}

} // namespace dwe::ui
