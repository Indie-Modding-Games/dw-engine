#include "touch_scroll_imgui.hpp"

#include <imgui.h>
#include <imgui_internal.h>

#include <unordered_map>

#include "touch_scroll.hpp"

namespace dwe::app::touch {
namespace {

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
  if (touch && io.MouseClicked[0] &&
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

} // namespace dwe::app::touch
