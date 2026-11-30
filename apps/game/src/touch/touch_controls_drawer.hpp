#pragma once

#include <dwe/core/error.hpp>
#include <dwe/input/touch/controls/touch_controls.hpp>
#include <dwe/input/touch/ds/ds_layout.hpp>
#include <dwe/render/drawer.hpp>
#include <dwe/render/quad_batch.hpp>
#include <dwe/render/renderer.hpp>

#include "touch_glyphs.hpp"
#include "touch_icon_set.hpp"

namespace dwe::app::touch {

// Draws the buttons of a TouchControls over the UI, and the DS format's panel ground and hinge.
class TouchControlsDrawer final : public render::Drawer {
public:
  static core::Result<TouchControlsDrawer> create(render::Renderer& renderer,
                                                  input::touch::TouchControls& controls);

  // Empty pictures fall back to the symbol.
  void setIcons(const TouchIconSet& icons) {
    icons_ = icons;
    hasIcons_ = true;
  }
  void setVisible(bool visible) { visible_ = visible; }
  // Only the DS format's panel ground and hinge strip, to go under the UI.
  void setFrameOnly(bool frameOnly) { frameOnly_ = frameOnly; }
  // Percent, +1000 while charging; -1 hides it (android::batteryState).
  void setBattery(int state) { battery_ = state; }
  void setDsLayout(const input::touch::DsLayout& layout) { ds_ = layout; }
  [[nodiscard]] bool visible() const { return visible_; }

  void draw(render::DrawContext& context) override;

private:
  TouchControlsDrawer(render::QuadBatch quads, render::TextureId white,
                      input::touch::TouchControls& controls, TouchGlyphs glyphs);

  void drawDsFrame(render::DrawContext& context);
  void drawBattery(render::DrawContext& context);
  void drawStick(float opacity);
  void drawRound(const input::touch::Control& control, float opacity);
  void drawMenuAction(const input::touch::Control& control, float opacity);
  void drawPills(float opacity);
  void put(glm::vec2 center, glm::vec2 size, render::TextureId texture, glm::vec4 color,
           float opacity);
  void pill(glm::vec2 center, glm::vec2 size, glm::vec4 color, float opacity);
  [[nodiscard]] render::TextureId icon(TouchIcon which) const;
  [[nodiscard]] TouchIcon iconOf(const input::touch::Control& control) const;

  render::QuadBatch quads_;
  render::TextureId white_;
  input::touch::TouchControls* controls_;
  bool visible_ = true;
  bool frameOnly_ = false;
  int battery_ = -1;
  input::touch::DsLayout ds_;
  TouchIconSet icons_{};
  bool hasIcons_ = false;
  TouchGlyphs glyphs_;
};

} // namespace dwe::app::touch
