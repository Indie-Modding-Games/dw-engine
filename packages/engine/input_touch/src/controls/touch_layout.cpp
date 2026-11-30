#include "touch_layout.hpp"

#include <dwe/input/touch/controls/fan_commands.hpp>
#include <dwe/input/touch/controls/touch_pad.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

#include "touch_constants.hpp"

namespace dwe::input::touch {
namespace {

using platform::GamepadButton;

enum class Anchor : std::uint8_t { Hub, MenuRow, TopMiddle };

struct Spot {
  Anchor anchor;
  glm::vec2 units;
};

struct ShapeRow {
  ControlKind kind;
  std::optional<GamepadButton> button;
  glm::vec2 sizeUnits;
  glm::vec4 tint;
  Spot field;
  std::optional<Spot> menu;
};

constexpr glm::vec2 Big{BigUnits};
constexpr glm::vec2 Round{RoundUnits};
constexpr glm::vec2 Bubble{BubbleUnits};
constexpr glm::vec2 Pill{PillWidthUnits, PillHeightUnits};
constexpr glm::vec2 SlotAboveHub{0.0F, -SlotAboveHubUnits};

constexpr std::array<ShapeRow, 6> FixedShapes{{
    {.kind = ControlKind::Hub,
     .button = GamepadButton::South,
     .sizeUnits = Big,
     .tint = ConfirmTint,
     .field = {.anchor = Anchor::Hub, .units = {0.0F, 0.0F}},
     .menu = Spot{.anchor = Anchor::MenuRow, .units = {0.0F, 0.0F}}},
    {.kind = ControlKind::Back,
     .button = GamepadButton::East,
     .sizeUnits = Round,
     .tint = CancelTint,
     .field = {.anchor = Anchor::Hub, .units = {-BackLeftOfHubUnits, 0.0F}},
     .menu = Spot{.anchor = Anchor::MenuRow, .units = {-BackLeftOfHubUnits, 0.0F}}},
    {.kind = ControlKind::Bubble,
     .button = GamepadButton::South,
     .sizeUnits = Bubble,
     .tint = ConfirmTint,
     .field = {.anchor = Anchor::Hub, .units = SlotAboveHub},
     .menu = std::nullopt},
    {.kind = ControlKind::FightBag,
     .button = GamepadButton::North,
     .sizeUnits = Bubble,
     .tint = PlainTint,
     .field = {.anchor = Anchor::Hub, .units = SlotAboveHub},
     .menu = Spot{.anchor = Anchor::MenuRow, .units = {-BagLeftOfHubUnits, 0.0F}}},
    {.kind = ControlKind::SelectPill,
     .button = GamepadButton::Back,
     .sizeUnits = Pill,
     .tint = PlainTint,
     .field = {.anchor = Anchor::TopMiddle, .units = {-PillFromMiddleUnits, PillDownUnits}},
     .menu = std::nullopt},
    {.kind = ControlKind::StartPill,
     .button = GamepadButton::Start,
     .sizeUnits = Pill,
     .tint = PlainTint,
     .field = {.anchor = Anchor::TopMiddle, .units = {PillFromMiddleUnits, PillDownUnits}},
     .menu = std::nullopt},
}};

struct Anchors {
  glm::vec2 hub;
  glm::vec2 menuRow;
  glm::vec2 topMiddle;
};

Anchors anchorsOf(const LayoutFrame& frame) {
  const float bigHalf = BigUnits * frame.unit * 0.5F;
  const float margin = MarginUnits * frame.unit;
  const glm::vec2 hub{std::min(frame.width * HubOfWidth, frame.width - margin - bigHalf),
                      std::min(frame.height * HubOfHeight, frame.height - margin - bigHalf)};
  return {.hub = hub,
          .menuRow = {hub.x, frame.height - (MenuRowLiftUnits * frame.unit) - bigHalf},
          .topMiddle = {frame.width * 0.5F, 0.0F}};
}

glm::vec2 pointOf(const Anchors& anchors, Anchor anchor) {
  switch (anchor) {
  case Anchor::Hub:
    return anchors.hub;
  case Anchor::MenuRow:
    return anchors.menuRow;
  case Anchor::TopMiddle:
    return anchors.topMiddle;
  }
  return anchors.hub;
}

glm::vec2 place(const LayoutFrame& frame, const Anchors& anchors, Spot spot) {
  return frame.origin + pointOf(anchors, spot.anchor) + spot.units * frame.unit;
}

ControlShape shapeOf(const LayoutFrame& frame, const Anchors& anchors, const ShapeRow& row,
                     std::size_t slot) {
  const glm::vec2 field = place(frame, anchors, row.field);
  return {.kind = row.kind,
          .button = row.button,
          .tint = row.tint,
          .slot = slot,
          .size = row.sizeUnits * frame.unit,
          .fieldCenter = field,
          .menuCenter = row.menu ? place(frame, anchors, *row.menu) : field};
}

ShapeRow menuActionRow(std::size_t slot) {
  const Spot spot{
      .anchor = Anchor::MenuRow,
      .units = {-(BackLeftOfHubUnits + (static_cast<float>(slot + 1) * MenuActionStepUnits)),
                0.0F}};
  return {.kind = ControlKind::MenuAction,
          .button = std::nullopt,
          .sizeUnits = Round,
          .tint = PlainTint,
          .field = spot,
          .menu = spot};
}

ControlShape fanShape(const LayoutFrame& frame, const Anchors& anchors, std::size_t slot) {
  const float share = static_cast<float>(slot) / static_cast<float>(FanCommands.size() - 1);
  const float angle = glm::radians(FanFirstAngle + ((FanLastAngle - FanFirstAngle) * share));
  const glm::vec2 center =
      frame.origin + anchors.hub +
      glm::vec2{std::cos(angle), -std::sin(angle)} * (FanRadiusUnits * frame.unit);
  return {.kind = ControlKind::FanItem,
          .button = std::nullopt,
          .tint = PlainTint,
          .slot = slot,
          .size = glm::vec2{FanItemUnits * frame.unit},
          .fieldCenter = center,
          .menuCenter = center};
}

} // namespace

float layoutUnit(float width, float height, float scale) {
  float unit = std::min(height * UnitOfHeight, width * UnitOfWidth);
  if (height > width) {
    unit = std::max(unit, width * PortraitUnit);
  }
  return unit * scale;
}

std::vector<ControlShape> layoutShapes(const LayoutFrame& frame) {
  const Anchors anchors = anchorsOf(frame);
  std::vector<ControlShape> shapes;
  for (const ShapeRow& row : FixedShapes) {
    shapes.push_back(shapeOf(frame, anchors, row, 0));
  }
  for (std::size_t slot = 0; slot < static_cast<std::size_t>(MaxMenuActions); ++slot) {
    shapes.push_back(shapeOf(frame, anchors, menuActionRow(slot), slot));
  }
  for (std::size_t slot = 0; slot < FanCommands.size(); ++slot) {
    shapes.push_back(fanShape(frame, anchors, slot));
  }
  return shapes;
}

glm::vec2 stickRest(const LayoutFrame& frame) {
  return frame.origin +
         glm::vec2{StickRestUnits * frame.unit, frame.height - (StickRestUnits * frame.unit)};
}

} // namespace dwe::input::touch
