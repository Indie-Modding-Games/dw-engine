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

} // namespace

std::optional<LayoutFrame> TouchLayout::fit(float windowWidth, float windowHeight) {
  const bool partial = inPanel();
  const glm::vec2 origin = partial ? glm::vec2{in_.area.x, in_.area.y} : glm::vec2{0.0F};
  const float width = partial ? in_.area.z : windowWidth;
  const float height = partial ? in_.area.w : windowHeight;
  if (width == laid_.width && height == laid_.height && in_.area == laid_.area &&
      in_.sizing.scale == laid_.scale && !controls_.empty()) {
    return std::nullopt;
  }
  const LayoutFrame frame{.origin = origin,
                          .width = width,
                          .height = height,
                          .unit = layoutUnit(width, height, in_.sizing.scale)};
  laid_ = {.area = in_.area,
           .scale = in_.sizing.scale,
           .width = width,
           .height = height,
           .unit = frame.unit,
           .reach = frame.unit * ReachUnits,
           .shapes = layoutShapes(frame)};
  applyTweaks(laid_.shapes, in_.tweaks.forWindow(width, height), frame.unit);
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
  const bool inZone = partial ? point.x < laid_.width * PanelStickZoneWidth &&
                                    point.y >= in_.area.y + (in_.area.w * PanelStickZoneTop)
                              : point.x < laid_.width * FieldStickZoneWidth;
  const bool inBand = !(in_.panel.menu || in_.panel.home) ||
                      point.y >= in_.area.y + (in_.area.w * (1.0F - MenuBandFraction));
  return !menuOpen && inArea && inZone && inBand;
}

} // namespace dwe::input::touch
