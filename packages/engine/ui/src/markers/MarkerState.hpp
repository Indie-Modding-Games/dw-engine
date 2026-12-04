#pragma once

#include <RmlUi/Core/Element.h>

namespace dwe::ui {

// The units the markers are written in: thousandths of a percent of the minimap and tenths of a
// degree.
inline constexpr float MarkerPositionSteps = 100'000.0F;
inline constexpr float MarkerHeadingSteps = 10.0F;

// What a mark on the minimap shows, so marks that did not move cost nothing.
struct MarkerState {
  bool visible = false;
  long u = 0;
  long v = 0;
  long heading = 0;
  bool pinned = false;
  bool operator==(const MarkerState&) const = default;
};

// A visible mark at (u, v), in parts of the disc from its top left corner, clamped to the disc.
[[nodiscard]] MarkerState markerAt(float u, float v, long heading, bool pinned);

// Shows a marker's state on its element: placed with left and top in percent of the disc, turned
// with a rotate() transform when `turned`, or hidden.
void showMarker(Rml::Element& element, const MarkerState& state, bool turned);

} // namespace dwe::ui
