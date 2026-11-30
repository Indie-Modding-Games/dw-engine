#include "touch_scroll_imgui.hpp"

#include <imgui_internal.h>

#include <unordered_map>

#include "touch_scroll.hpp"

namespace dwe::app::touch {
namespace {

// The ID of the slider being dragged, so a scroll area does not take its drag.
ImGuiID gSliderActive = 0;

std::unordered_map<ImGuiID, DragScroll>& states() {
  static std::unordered_map<ImGuiID, DragScroll> map;
  return map;
}

} // namespace

void scrollByDragging(float thresholdPx) {
  const ImGuiIO& io = ImGui::GetIO();
  const ImGuiID id = ImGui::GetID("##touch_scroll");
  DragScroll& drag =
      states().try_emplace(id, ScrollTuning{.thresholdPx = thresholdPx}).first->second;

  const bool touch = io.MouseSource == ImGuiMouseSource_TouchScreen;
  if (touch && io.MouseClicked[0] && gSliderActive == 0 &&
      ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows |
                             ImGuiHoveredFlags_AllowWhenBlockedByActiveItem)) {
    drag.press(io.MousePos.y, ImGui::GetScrollY());
  }
  if (drag.pressed()) {
    if (!io.MouseDown[0]) {
      drag.release();
    } else if (const auto target = drag.move(io.MousePos.y, io.DeltaTime)) {
      // The touch became a drag: the item under the finger must not fire when it lifts.
      ImGui::ClearActiveID();
      ImGui::SetScrollY(*target);
    }
    return;
  }
  if (const auto next = drag.coast(ImGui::GetScrollY(), ImGui::GetScrollMaxY(), io.DeltaTime)) {
    ImGui::SetScrollY(*next);
  }
}

std::optional<float> sliderBehavior(const char* id, ImVec2 min, ImVec2 max, float trackLeft,
                                    float trackRight, float lo, float hi, float step, bool* held) {
  ImGui::SetCursorScreenPos(min);
  ImGui::InvisibleButton(id, {max.x - min.x, max.y - min.y});
  const bool active = ImGui::IsItemActive();
  const ImGuiID itemId = ImGui::GetItemID();
  if (held != nullptr) {
    *held = active;
  }
  if (active) {
    gSliderActive = itemId;
    return sliderValueAt(ImGui::GetIO().MousePos.x, trackLeft, trackRight, lo, hi, step);
  }
  if (gSliderActive == itemId) {
    gSliderActive = 0;
  }
  return std::nullopt;
}

} // namespace dwe::app::touch
