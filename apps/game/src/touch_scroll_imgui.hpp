#pragma once

#include <imgui.h>

#include <optional>

namespace dwe::app::touch {

// Call inside a scrolling window (a child, a combo's popup) after its content, before End: lets a
// finger scroll it by dragging anywhere in it. A drag cancels the press on the item under the
// finger, so it does not count as a tap. `thresholdPx` is the drag threshold in pixels.
void scrollByDragging(float thresholdPx);

// A slider behaviour over the rectangle [min, max] (the touch target; keep it at least 48 dp tall)
// with the track between trackLeft and trackRight. Gives the new value while the finger or mouse
// is on it (also on the first touch), nothing otherwise. `held` tells that it is being dragged.
std::optional<float> sliderBehavior(const char* id, ImVec2 min, ImVec2 max, float trackLeft,
                                    float trackRight, float lo, float hi, float step, bool* held);

} // namespace dwe::app::touch
