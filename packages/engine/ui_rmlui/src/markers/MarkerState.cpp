#include "markers/MarkerState.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <string>

namespace dwe::ui {
namespace {

std::string percent(float value) {
  return std::format("{:.3f}%", value * 100.0F);
}

} // namespace

MarkerState markerAt(float u, float v, long heading, bool pinned) {
  return MarkerState{
      .visible = true,
      .u = std::lround(std::clamp(u, 0.0F, 1.0F) * MarkerPositionSteps),
      .v = std::lround(std::clamp(v, 0.0F, 1.0F) * MarkerPositionSteps),
      .heading = heading,
      .pinned = pinned,
  };
}

void showMarker(Rml::Element& element, const MarkerState& state, bool turned) {
  if (!state.visible) {
    element.SetProperty("display", "none");
    return;
  }
  element.SetProperty("display", "block");
  element.SetProperty("left", percent(static_cast<float>(state.u) / MarkerPositionSteps));
  element.SetProperty("top", percent(static_cast<float>(state.v) / MarkerPositionSteps));
  if (turned) {
    element.SetProperty(
        "transform",
        std::format("rotate({:.1f}deg)", static_cast<float>(state.heading) / MarkerHeadingSteps));
  }
  element.SetClass("pinned", state.pinned);
}

} // namespace dwe::ui
