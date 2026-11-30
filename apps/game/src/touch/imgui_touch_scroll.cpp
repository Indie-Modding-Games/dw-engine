#include "imgui_touch_scroll.hpp"

#include <dwe/input/touch/scroll/fling_scroller.hpp>

#include <imgui.h>
#include <imgui_internal.h>

#include <unordered_map>

#include "imgui_fling_tuning.hpp"

namespace dwe::app::touch {
namespace {

class ImGuiScrollTarget final : public input::touch::ScrollTarget {
public:
  [[nodiscard]] float offset() const override { return ImGui::GetScrollY(); }
  [[nodiscard]] float maxOffset() const override { return ImGui::GetScrollMaxY(); }
  void scrollTo(float offset) override { ImGui::SetScrollY(offset); }
};

std::unordered_map<ImGuiID, input::touch::FlingScroller>& scrollers() {
  static std::unordered_map<ImGuiID, input::touch::FlingScroller> map;
  return map;
}

input::touch::FlingTuning tuningWith(float thresholdPx) {
  input::touch::FlingTuning tuning = ImGuiFlingTuning;
  tuning.dragThreshold = thresholdPx;
  return tuning;
}

} // namespace

void scrollByDragging(float thresholdPx) {
  const ImGuiIO& io = ImGui::GetIO();
  const ImGuiID id = ImGui::GetID("##touch_scroll");
  input::touch::FlingScroller& scroller =
      scrollers().try_emplace(id, tuningWith(thresholdPx)).first->second;
  ImGuiScrollTarget target;
  const double now = ImGui::GetTime();

  const bool touch = io.MouseSource == ImGuiMouseSource_TouchScreen;
  if (touch && io.MouseClicked[0] &&
      ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows |
                             ImGuiHoveredFlags_AllowWhenBlockedByActiveItem)) {
    scroller.press(target, {.along = io.MousePos.y}, now);
  }
  if (scroller.pressed()) {
    if (!io.MouseDown[0]) {
      scroller.release(now);
    } else if (scroller.move(target, {.along = io.MousePos.y}, now) !=
               input::touch::DragStep::None) {
      ImGui::ClearActiveID();
    }
    return;
  }
  scroller.coast(target, io.DeltaTime);
}

} // namespace dwe::app::touch
