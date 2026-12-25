#include "controls/TouchLayout.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

#include "ds/TouchMenuBand.hpp"
#include "touch_constants.hpp"
#include "touch_layout.hpp"

namespace dwe::input::touch {
namespace {

// The controls of the new shapes, keeping the press and glow of those that were already there.
std::vector<Control> placedControls(const std::vector<ControlShape>& shapes,
                                    const std::vector<Control>& old) {
  std::vector<Control> placed;
  placed.reserve(shapes.size());
  for (const ControlShape& shape : shapes) {
    const auto before = std::ranges::find_if(old, [&](const Control& control) {
      return control.kind == shape.kind && control.slot == shape.slot;
    });
    const bool kept = before != old.end();
    placed.push_back({.kind = shape.kind,
                      .button = shape.button,
                      .position = shape.fieldCenter - shape.size * 0.5F,
                      .size = shape.size,
                      .tint = shape.tint,
                      .slot = shape.slot,
                      .pressed = kept && before->pressed,
                      .glow = kept ? before->glow : 0.0F,
                      .menuButtonHeld = kept ? before->menuButtonHeld : std::nullopt});
  }
  return placed;
}

// The part of `area` (x, y, width, height) that no inset of the window covers.
glm::vec4 clearOf(glm::vec4 insets, glm::vec4 area, glm::vec2 window) {
  const glm::vec2 most = window * MaxInsetOfWindow;
  const glm::vec2 before = glm::min(glm::vec2{insets.x, insets.y}, most);
  const glm::vec2 after = window - glm::min(glm::vec2{insets.z, insets.w}, most);
  const glm::vec2 start = glm::max(glm::vec2{area.x, area.y}, before);
  const glm::vec2 end = glm::min(glm::vec2{area.x + area.z, area.y + area.w}, after);
  return {start, end - start};
}

} // namespace

std::optional<LayoutFrame> TouchLayout::fit(float windowWidth, float windowHeight) {
  const glm::vec2 window{windowWidth, windowHeight};
  const glm::vec4 area =
      clearOf(in_.insets, inPanel() ? in_.area : glm::vec4{0.0F, 0.0F, window}, window);
  if (area == laid_.area && in_.sizing.scale == laid_.scale && !controls_.empty()) {
    return std::nullopt;
  }
  const LayoutFrame frame{.origin = {area.x, area.y},
                          .width = area.z,
                          .height = area.w,
                          .unit = layoutUnit(area.z, area.w, in_.sizing.scale)};
  laid_ = {.area = area,
           .scale = in_.sizing.scale,
           .unit = frame.unit,
           .reach = frame.unit * ReachUnits,
           .shapes = layoutShapes(frame)};
  applyTweaks(laid_.shapes, in_.tweaks.forWindow(area.z, area.w), frame.unit);
  controls_ = placedControls(laid_.shapes, controls_);
  return frame;
}

void TouchLayout::place(Placement mode) {
  if (controls_.empty()) {
    return;
  }
  const auto indexOf = [&](ControlKind kind) {
    return static_cast<std::size_t>(std::ranges::find(controls_, kind, &Control::kind) -
                                    controls_.begin());
  };
  const std::size_t hub = indexOf(ControlKind::Hub);
  const std::size_t bubble = indexOf(ControlKind::Bubble);
  for (std::size_t i = 0; i < controls_.size(); ++i) {
    std::size_t from = i;
    if (mode == Placement::Swapped && i == hub) {
      from = bubble;
    } else if (mode == Placement::Swapped && i == bubble) {
      from = hub;
    }
    const ControlShape& shape = laid_.shapes[from];
    const glm::vec2 center = mode == Placement::Menu ? shape.menuCenter : shape.fieldCenter;
    controls_[i].size = shape.size;
    controls_[i].position = center - shape.size * 0.5F;
  }
}

bool TouchLayout::startsStick(glm::vec2 point, bool menuOpen) const {
  const bool partial = inPanel();
  const float areaBottom = in_.area.y + in_.area.w;
  const bool inArea = !partial || (point.y >= in_.area.y && point.y < areaBottom);
  const float fromLeft = point.x - laid_.area.x;
  const bool inZone = partial ? fromLeft < laid_.area.z * PanelStickZoneWidth &&
                                    point.y >= in_.area.y + (in_.area.w * PanelStickZoneTop)
                              : fromLeft < laid_.area.z * FieldStickZoneWidth;
  const bool inBand = !(in_.panel.menu || in_.panel.home) ||
                      point.y >= in_.area.y + (in_.area.w * (1.0F - MenuBandFraction));
  return !menuOpen && inArea && inZone && inBand;
}

} // namespace dwe::input::touch
