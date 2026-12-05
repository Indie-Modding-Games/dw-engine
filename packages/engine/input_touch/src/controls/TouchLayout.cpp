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
  const glm::vec2 origin = partial ? glm::vec2{area_.x, area_.y} : glm::vec2{0.0F};
  const float width = partial ? area_.z : windowWidth;
  const float height = partial ? area_.w : windowHeight;
  if (width == laid_.width && height == laid_.height && area_ == laid_.area &&
      sizing_.scale == laid_.scale && !controls_.empty()) {
    return std::nullopt;
  }
  laid_ = {.area = area_, .scale = sizing_.scale, .width = width, .height = height};
  const LayoutFrame frame{.origin = origin,
                          .width = width,
                          .height = height,
                          .unit = layoutUnit(width, height, sizing_.scale)};
  reach_ = frame.unit * ReachUnits;
  shapes_ = layoutShapes(frame);
  controls_ = placedControls(shapes_, controls_);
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
    const ControlShape& shape = shapes_[from];
    const glm::vec2 center = mode == Placement::Menu ? shape.menuCenter : shape.fieldCenter;
    controls_[i].size = shape.size;
    controls_[i].position = center - shape.size * 0.5F;
  }
}

bool TouchLayout::startsStick(glm::vec2 point, bool menuOpen) const {
  const bool partial = inPanel();
  const float areaBottom = area_.y + area_.w;
  const bool inArea = !partial || (point.y >= area_.y && point.y < areaBottom);
  const bool inZone = partial ? point.x < laid_.width * PanelStickZoneWidth &&
                                    point.y >= area_.y + (area_.w * PanelStickZoneTop)
                              : point.x < laid_.width * FieldStickZoneWidth;
  const bool inBand =
      !(panel_.menu || panel_.home) || point.y >= area_.y + (area_.w * (1.0F - MenuBandFraction));
  return !menuOpen && inArea && inZone && inBand;
}

} // namespace dwe::input::touch
