#pragma once

#include <FlingScroller.hpp>

#include <imgui.h>

#include <unordered_map>

namespace dwe::app::touch {

// A finger drags ImGui's scrolling windows from anywhere in them: one fling per window, kept by
// whoever draws them.
class ImGuiTouchScroll {
public:
  // Inside a scrolling window, after its content and before End: a drag cancels the press on the
  // item under the finger.
  void dragWindow(float thresholdPx);

private:
  std::unordered_map<ImGuiID, input::touch::FlingScroller> scrollers_;
};

} // namespace dwe::app::touch
