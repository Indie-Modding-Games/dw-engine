#include "touch_controls_drawer.hpp"

#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <array>
#include <utility>

#include "touch_shapes.hpp"

namespace dwe::app::touch {
namespace {

using input::touch::Control;
using input::touch::ControlKind;
using input::touch::TouchAction;
using platform::GamepadButton;

// By fan slot, in the order of input::touch::FanCommands.
constexpr std::array<TouchIcon, 5> FanIcons{TouchIcon::Praise, TouchIcon::Scold, TouchIcon::Sleep,
                                            TouchIcon::Items, TouchIcon::Partner};

struct PillLook {
  ControlKind kind;
  render::TextureId TouchGlyphs::* symbol;
  float fill;
};

constexpr std::array<PillLook, 2> Pills{{
    {.kind = ControlKind::SelectPill, .symbol = &TouchGlyphs::back, .fill = 0.6F},
    {.kind = ControlKind::StartPill, .symbol = &TouchGlyphs::menu, .fill = 0.6F},
}};

glm::vec2 centerOf(const Control& control) {
  return control.position + control.size * 0.5F;
}

TouchIcon actionIcon(TouchAction action) {
  return static_cast<TouchIcon>(std::to_underlying(action));
}

bool isPill(const Control& control) {
  return control.kind == ControlKind::SelectPill || control.kind == ControlKind::StartPill;
}

} // namespace

core::Result<TouchControlsDrawer>
TouchControlsDrawer::create(render::Renderer& renderer, input::touch::TouchControls& controls) {
  auto quads = render::QuadBatch::create(renderer);
  if (!quads) {
    return std::unexpected{quads.error()};
  }
  auto glyphs = makeTouchGlyphs(renderer);
  if (!glyphs) {
    return std::unexpected{glyphs.error()};
  }
  return TouchControlsDrawer{std::move(*quads), renderer.whiteTexture(), controls, *glyphs};
}

TouchControlsDrawer::TouchControlsDrawer(render::QuadBatch quads, render::TextureId white,
                                         input::touch::TouchControls& controls, TouchGlyphs glyphs)
    : quads_(std::move(quads)), white_(white), controls_(&controls), glyphs_(glyphs) {}

void TouchControlsDrawer::drawDsFrame(render::DrawContext& context) {
  const auto width = static_cast<float>(context.extent().width);
  const float shown = ds_.progress;
  const auto rect = [&](float x, float y, float w, float h, glm::vec4 color) {
    color.a *= shown;
    quads_.add({.position = {x, y}, .size = {w, h}, .color = color, .texture = white_});
  };
  const auto top = static_cast<float>(ds_.hingeTop);
  const auto hinge = static_cast<float>(ds_.hingeHeight);
  rect(0.0F, static_cast<float>(ds_.panelTop), width, static_cast<float>(ds_.panelHeight),
       {0.05F, 0.07F, 0.13F, 1.0F});
  rect(0.0F, top, width, hinge, {0.02F, 0.03F, 0.06F, 1.0F});
  const float edge = std::max(2.0F, hinge * 0.14F);
  rect(0.0F, top, width, edge, {0.35F, 0.55F, 0.85F, 1.0F});
  rect(0.0F, top + hinge - edge, width, edge, {0.35F, 0.55F, 0.85F, 1.0F});
  const float notch = hinge * 0.34F;
  const float step = notch * 2.6F;
  for (int index = 1; step * static_cast<float>(index) < width - step; ++index) {
    const float x = step * static_cast<float>(index);
    rect(x, top + ((hinge - notch) * 0.5F), notch * 1.6F, notch, {0.12F, 0.2F, 0.35F, 1.0F});
  }
}

void TouchControlsDrawer::drawBattery(render::DrawContext& context) {
  if (battery_ < 0) {
    return;
  }
  const bool charging = battery_ >= 1000;
  const float level = static_cast<float>(battery_ % 1000) / 100.0F;
  const auto width = static_cast<float>(context.extent().width);
  const auto height = static_cast<float>(context.extent().height);
  const float h = std::clamp(std::min(width, height) * 0.03F, 22.0F, 52.0F);
  const float w = h * 1.9F;
  const float line = std::max(2.0F, h * 0.09F);
  const glm::vec2 at{h * 0.9F, h * 0.7F};
  const glm::vec4 outline{1.0F, 1.0F, 1.0F, 0.85F};
  const auto rect = [&](float x, float y, float rw, float rh, glm::vec4 color) {
    quads_.add(
        {.position = {at.x + x, at.y + y}, .size = {rw, rh}, .color = color, .texture = white_});
  };
  rect(-line * 1.5F, -line * 1.5F, w + (line * 3.0F), h + (line * 3.0F), {0.0F, 0.0F, 0.0F, 0.35F});
  rect(0.0F, 0.0F, w, line, outline);
  rect(0.0F, h - line, w, line, outline);
  rect(0.0F, 0.0F, line, h, outline);
  rect(w - line, 0.0F, line, h, outline);
  rect(w, h * 0.3F, line * 1.8F, h * 0.4F, outline);
  glm::vec4 fill{0.35F, 0.85F, 0.4F, 0.95F};
  if (charging) {
    fill = {0.35F, 0.7F, 1.0F, 0.95F};
  } else if (level < 0.15F) {
    fill = {0.95F, 0.25F, 0.2F, 0.95F};
  } else if (level < 0.30F) {
    fill = {0.98F, 0.75F, 0.2F, 0.95F};
  }
  const float inner = (w - (line * 4.0F)) * std::clamp(level, 0.0F, 1.0F);
  rect(line * 2.0F, line * 2.0F, inner, h - (line * 4.0F), fill);
}

void TouchControlsDrawer::put(glm::vec2 center, glm::vec2 size, render::TextureId texture,
                              glm::vec4 color, float opacity) {
  color.a *= opacity;
  quads_.add({.position = center - size * 0.5F, .size = size, .color = color, .texture = texture});
}

// Two round ends and the stretch between them (a column of the disc, stretched).
void TouchControlsDrawer::pill(glm::vec2 center, glm::vec2 size, glm::vec4 color, float opacity) {
  color.a *= opacity;
  const float cap = size.y * 0.5F;
  const glm::vec2 low = center - size * 0.5F;
  quads_.add({.position = low,
              .size = {cap, size.y},
              .uvMax = {0.5F, 1.0F},
              .color = color,
              .texture = glyphs_.disc});
  quads_.add({.position = {low.x + size.x - cap, low.y},
              .size = {cap, size.y},
              .uvMin = {0.5F, 0.0F},
              .color = color,
              .texture = glyphs_.disc});
  quads_.add({.position = {low.x + cap, low.y},
              .size = {size.x - (cap * 2.0F), size.y},
              .uvMin = {0.5F, 0.0F},
              .uvMax = {0.5F, 1.0F},
              .color = color,
              .texture = glyphs_.disc});
}

render::TextureId TouchControlsDrawer::icon(TouchIcon which) const {
  return icons_.at(std::to_underlying(which));
}

TouchIcon TouchControlsDrawer::iconOf(const Control& control) const {
  switch (control.kind) {
  case ControlKind::Hub:
    return controls_->scene().careShown || controls_->scene().action == TouchAction::Praise
               ? TouchIcon::Player
               : actionIcon(controls_->scene().action);
  case ControlKind::FightBag:
    return TouchIcon::Items;
  case ControlKind::FanItem:
    return FanIcons.at(control.slot);
  case ControlKind::Back:
    return TouchIcon::Back;
  default:
    return actionIcon(controls_->scene().action);
  }
}

void TouchControlsDrawer::drawStick(float opacity) {
  if (!controls_->stickShown()) {
    return;
  }
  const input::touch::Stick& stick = controls_->stick();
  const float diameter = stick.radius * 2.0F;
  put(stick.center, glm::vec2{diameter}, glyphs_.disc,
      {1.0F, 1.0F, 1.0F, stick.active ? 0.12F : 0.06F}, opacity);
  put(stick.center, glm::vec2{diameter}, glyphs_.ring,
      {1.0F, 1.0F, 1.0F, stick.active ? 0.35F : 0.18F}, opacity);
  put(stick.knob, glm::vec2{stick.radius * 0.8F}, glyphs_.disc,
      {1.0F, 1.0F, 1.0F, stick.active ? 0.55F : 0.22F}, opacity);
}

void TouchControlsDrawer::drawMenuAction(const Control& control, float opacity) {
  const float scale = 0.94F - (0.1F * control.glow);
  const glm::vec2 center = centerOf(control);
  put(center, control.size * scale, glyphs_.disc, {1.0F, 1.0F, 1.0F, 0.16F + (0.3F * control.glow)},
      opacity);
  put(center, control.size * scale, glyphs_.ring, {1.0F, 1.0F, 1.0F, 0.45F}, opacity);
  const GamepadButton button = controls_->scene().menuActions[control.slot];
  const glm::vec2 inner = control.size * scale * 0.62F;
  if (button == GamepadButton::West && hasIcons_) {
    put(center, inner * 1.2F, icon(TouchIcon::Player), {1.0F, 1.0F, 1.0F, 0.92F}, opacity);
  } else if (button == GamepadButton::LeftShoulder) {
    put(center, inner, glyphs_.letterL, {1.0F, 1.0F, 1.0F, 0.9F}, opacity);
  } else if (button == GamepadButton::North) {
    put(center, inner, glyphs_.menu, {1.0F, 1.0F, 1.0F, 0.9F}, opacity);
  } else {
    put(center, inner, glyphs_.refresh, {1.0F, 1.0F, 1.0F, 0.9F}, opacity);
  }
}

void TouchControlsDrawer::drawRound(const Control& control, float opacity) {
  if (control.kind == ControlKind::MenuAction) {
    drawMenuAction(control, opacity);
    return;
  }
  const float scale = 0.94F - (0.1F * control.glow);
  const bool hub = control.kind == ControlKind::Hub;
  const glm::vec3 tint = hub ? glm::vec3{control.tint} : glm::vec3{1.0F};
  put(centerOf(control), control.size * scale, glyphs_.disc,
      {tint, (hub ? 0.2F : 0.16F) + (0.3F * control.glow)}, opacity);
  put(centerOf(control), control.size * scale, glyphs_.ring, {tint, hub ? 0.7F : 0.45F}, opacity);
  if (hasIcons_) {
    put(centerOf(control), control.size * scale * (hub ? 0.78F : 0.7F), icon(iconOf(control)),
        {1.0F, 1.0F, 1.0F, 0.92F}, opacity);
  }
}

void TouchControlsDrawer::drawPills(float opacity) {
  for (const PillLook& look : Pills) {
    const auto control =
        std::ranges::find(controls_->frame().controls(), look.kind, &Control::kind);
    if (control == controls_->frame().controls().end() || !controls_->active(*control)) {
      continue;
    }
    const float scale = 1.0F - (0.06F * control->glow);
    pill(centerOf(*control), control->size * scale,
         {1.0F, 1.0F, 1.0F, 0.16F + (0.3F * control->glow)}, opacity);
    put(centerOf(*control), glm::vec2{control->size.y * look.fill * 1.5F}, glyphs_.*look.symbol,
        {1.0F, 1.0F, 1.0F, 0.7F + (0.3F * control->glow)}, opacity);
  }
}

void TouchControlsDrawer::draw(render::DrawContext& context) {
  if (frameOnly_) {
    if (ds_.active) {
      quads_.clear();
      drawDsFrame(context);
      quads_.draw(context);
    }
    return;
  }
  if (!visible_) {
    quads_.clear();
    drawBattery(context);
    quads_.draw(context);
    return;
  }
  controls_->layout(static_cast<float>(context.extent().width),
                    static_cast<float>(context.extent().height));
  const float opacity = controls_->opacity(SDL_GetTicks());
  quads_.clear();
  drawBattery(context);
  drawStick(opacity);
  // The hub is drawn last, over the rest.
  for (const bool hubPass : {false, true}) {
    for (const Control& control : controls_->frame().controls()) {
      if (isPill(control) || (control.kind == ControlKind::Hub) != hubPass ||
          !controls_->active(control)) {
        continue;
      }
      drawRound(control, opacity);
    }
  }
  drawPills(opacity);
  quads_.draw(context);
}

} // namespace dwe::app::touch
