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

// The DS format's panel ground and hinge strip.
void drawDsFrame(render::QuadBatch& quads, render::TextureId white,
                 const input::touch::DsLayout& ds, float width) {
  const float shown = ds.progress;
  const auto rect = [&](float x, float y, float w, float h, glm::vec4 color) {
    color.a *= shown;
    quads.add({.position = {x, y}, .size = {w, h}, .color = color, .texture = white});
  };
  const auto top = static_cast<float>(ds.hingeTop);
  const auto hinge = static_cast<float>(ds.hingeHeight);
  rect(0.0F, static_cast<float>(ds.panelTop), width, static_cast<float>(ds.panelHeight),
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

// The battery's level, percent and +1000 while charging; none below 0.
void drawBattery(render::QuadBatch& quads, render::TextureId white, int battery,
                 render::DrawContext& context) {
  if (battery < 0) {
    return;
  }
  const bool charging = battery >= 1000;
  const float level = static_cast<float>(battery % 1000) / 100.0F;
  const auto width = static_cast<float>(context.extent().width);
  const auto height = static_cast<float>(context.extent().height);
  const float h = std::clamp(std::min(width, height) * 0.03F, 22.0F, 52.0F);
  const float w = h * 1.9F;
  const float line = std::max(2.0F, h * 0.09F);
  const glm::vec2 at{h * 0.9F, h * 0.7F};
  const glm::vec4 outline{1.0F, 1.0F, 1.0F, 0.85F};
  const auto rect = [&](float x, float y, float rw, float rh, glm::vec4 color) {
    quads.add(
        {.position = {at.x + x, at.y + y}, .size = {rw, rh}, .color = color, .texture = white});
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

void put(render::QuadBatch& quads, glm::vec2 center, glm::vec2 size, render::TextureId texture,
         glm::vec4 color, float opacity) {
  color.a *= opacity;
  quads.add({.position = center - size * 0.5F, .size = size, .color = color, .texture = texture});
}

// Two round ends and the stretch between them (a column of the disc, stretched).
void pill(render::QuadBatch& quads, render::TextureId disc, glm::vec2 center, glm::vec2 size,
          glm::vec4 color, float opacity) {
  color.a *= opacity;
  const float cap = size.y * 0.5F;
  const glm::vec2 low = center - size * 0.5F;
  quads.add({.position = low,
             .size = {cap, size.y},
             .uvMax = {0.5F, 1.0F},
             .color = color,
             .texture = disc});
  quads.add({.position = {low.x + size.x - cap, low.y},
             .size = {cap, size.y},
             .uvMin = {0.5F, 0.0F},
             .color = color,
             .texture = disc});
  quads.add({.position = {low.x + cap, low.y},
             .size = {size.x - (cap * 2.0F), size.y},
             .uvMin = {0.5F, 0.0F},
             .uvMax = {0.5F, 1.0F},
             .color = color,
             .texture = disc});
}

TouchIcon iconOf(const input::touch::TouchControls& controls, const Control& control) {
  switch (control.kind) {
  case ControlKind::Hub:
    return controls.scene().careShown || controls.scene().action == TouchAction::Praise
               ? TouchIcon::Player
               : actionIcon(controls.scene().action);
  case ControlKind::FightBag:
    return TouchIcon::Items;
  case ControlKind::FanItem:
    return FanIcons.at(control.slot);
  case ControlKind::Back:
    return TouchIcon::Back;
  default:
    return actionIcon(controls.scene().action);
  }
}

void drawStick(render::QuadBatch& quads, const TouchGlyphs& glyphs,
               const input::touch::TouchControls& controls, float opacity) {
  if (!controls.stickShown()) {
    return;
  }
  const input::touch::Stick& stick = controls.stick();
  const float diameter = stick.radius * 2.0F;
  put(quads, stick.center, glm::vec2{diameter}, glyphs.disc,
      {1.0F, 1.0F, 1.0F, stick.active ? 0.12F : 0.06F}, opacity);
  put(quads, stick.center, glm::vec2{diameter}, glyphs.ring,
      {1.0F, 1.0F, 1.0F, stick.active ? 0.35F : 0.18F}, opacity);
  put(quads, stick.knob, glm::vec2{stick.radius * 0.8F}, glyphs.disc,
      {1.0F, 1.0F, 1.0F, stick.active ? 0.55F : 0.22F}, opacity);
}

void drawPills(render::QuadBatch& quads, const TouchGlyphs& glyphs,
               const input::touch::TouchControls& controls, float opacity) {
  for (const PillLook& look : Pills) {
    const auto control = std::ranges::find(controls.frame().controls(), look.kind, &Control::kind);
    if (control == controls.frame().controls().end() || !controls.active(*control)) {
      continue;
    }
    const float scale = 1.0F - (0.06F * control->glow);
    pill(quads, glyphs.disc, centerOf(*control), control->size * scale,
         {1.0F, 1.0F, 1.0F, 0.16F + (0.3F * control->glow)}, opacity);
    put(quads, centerOf(*control), glm::vec2{control->size.y * look.fill * 1.5F},
        glyphs.*look.symbol, {1.0F, 1.0F, 1.0F, 0.7F + (0.3F * control->glow)}, opacity);
  }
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

void TouchControlsDrawer::drawMenuAction(const Control& control, float opacity) {
  const float scale = 0.94F - (0.1F * control.glow);
  const glm::vec2 center = centerOf(control);
  put(quads_, center, control.size * scale, glyphs_.disc,
      {1.0F, 1.0F, 1.0F, 0.16F + (0.3F * control.glow)}, opacity);
  put(quads_, center, control.size * scale, glyphs_.ring, {1.0F, 1.0F, 1.0F, 0.45F}, opacity);
  const GamepadButton button = controls_->scene().menuActions[control.slot];
  const glm::vec2 inner = control.size * scale * 0.62F;
  if (button == GamepadButton::West && icons_) {
    put(quads_, center, inner * 1.2F, icons_->at(std::to_underlying(TouchIcon::Player)),
        {1.0F, 1.0F, 1.0F, 0.92F}, opacity);
  } else if (button == GamepadButton::LeftShoulder) {
    put(quads_, center, inner, glyphs_.letterL, {1.0F, 1.0F, 1.0F, 0.9F}, opacity);
  } else if (button == GamepadButton::North) {
    put(quads_, center, inner, glyphs_.menu, {1.0F, 1.0F, 1.0F, 0.9F}, opacity);
  } else {
    put(quads_, center, inner, glyphs_.refresh, {1.0F, 1.0F, 1.0F, 0.9F}, opacity);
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
  put(quads_, centerOf(control), control.size * scale, glyphs_.disc,
      {tint, (hub ? 0.2F : 0.16F) + (0.3F * control.glow)}, opacity);
  put(quads_, centerOf(control), control.size * scale, glyphs_.ring, {tint, hub ? 0.7F : 0.45F},
      opacity);
  if (icons_) {
    put(quads_, centerOf(control), control.size * scale * (hub ? 0.78F : 0.7F),
        icons_->at(std::to_underlying(iconOf(*controls_, control))), {1.0F, 1.0F, 1.0F, 0.92F},
        opacity);
  }
}

void TouchControlsDrawer::draw(render::DrawContext& context) {
  if (frameOnly_) {
    if (ds_.active) {
      quads_.clear();
      drawDsFrame(quads_, white_, ds_, static_cast<float>(context.extent().width));
      quads_.draw(context);
    }
    return;
  }
  if (!visible_) {
    quads_.clear();
    drawBattery(quads_, white_, battery_, context);
    quads_.draw(context);
    return;
  }
  controls_->layout(static_cast<float>(context.extent().width),
                    static_cast<float>(context.extent().height));
  const float opacity = controls_->opacity(SDL_GetTicks());
  quads_.clear();
  drawBattery(quads_, white_, battery_, context);
  drawStick(quads_, glyphs_, *controls_, opacity);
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
  drawPills(quads_, glyphs_, *controls_, opacity);
  quads_.draw(context);
}

} // namespace dwe::app::touch
