#include "document/DpScale.hpp"

#include <dwe/ui/ui.hpp>

#include <algorithm>
#include <cmath>

namespace dwe::ui {

float dpRatioFor(int width, int height, float scale) {
  constexpr float FullDesignAspect = DesignWidth / DesignHeight;
  const float aspect = static_cast<float>(width) / static_cast<float>(std::max(height, 1));
  // 1 from 4:3 up; down to DesignWidth / NarrowestDesignWidth at 1:1 and narrower.
  const float narrow = DesignWidth / NarrowestDesignWidth;
  const float fullness = std::clamp(
      narrow + ((aspect - 1.0F) * (1.0F - narrow) / (FullDesignAspect - 1.0F)), narrow, 1.0F);
  const float fit =
      std::min(static_cast<float>(height) / DesignHeight, static_cast<float>(width) / DesignWidth);
  return std::clamp(fit * fullness, MinDpRatio, MaxDpRatio) * scale;
}

std::optional<float> validScale(float scale) {
  if (!std::isfinite(scale)) {
    return std::nullopt;
  }
  return std::clamp(scale, Ui::MinScale, Ui::MaxScale);
}

} // namespace dwe::ui
