#pragma once

#include <dwe/input/touch/controls/touch_controls.hpp>
#include <dwe/input/touch/ds/ds_layout.hpp>
#include <dwe/platform/window.hpp>
#include <dwe/rhi/types.hpp>
#include <dwe/ui/ui.hpp>

#include <optional>

namespace dwe::app {

class PlaySession;

// The DS format of a foldable half open: the game in the upper half, the panel with the menus and
// the touch buttons in the lower (apps/docs/architecture/ui.md, «The DS format»).
class DsPanel {
public:
  // Before the frame's events: the layout of this window at the hinge's angle.
  void measure(platform::PixelSize window);
  [[nodiscard]] const input::touch::DsLayout& layout() const { return layout_; }
  // The panel is shown: the DS format at least half on.
  [[nodiscard]] bool open() const;
  // The part of the window the game draws in; the whole window outside the DS format.
  [[nodiscard]] std::optional<rhi::Extent> gameRegion() const;
  // Before the UI's update: the screens' halves, the DigiBuddy home and the stick's freedom.
  void apply(ui::Ui& ui, input::touch::TouchControls& controls, bool touchShown, PlaySession* play);
  // A menu is open in the panel but the stick still walks the partner (the last apply's).
  [[nodiscard]] bool panelWalks() const { return panelWalks_; }

private:
  static constexpr float OpenProgress = 0.5F;

  void showHome(ui::Ui& ui, bool home);

  platform::PixelSize window_{};
  input::touch::DsLayout layout_;
  bool homeShown_ = false;
  bool panelWalks_ = false;
};

} // namespace dwe::app
