#include "ds_panel.hpp"

#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>
#include <dwe/input/touch/ds/ds_format.hpp>

#include <cstdint>

#include "../android/device_sensors.hpp"
#include "../common.hpp"
#include "core/ui/Messages.hpp"
#include "play/session/PlaySession.hpp"

namespace dwe::app {

void DsPanel::measure(platform::PixelSize window) {
  window_ = window;
  const float fold = android::foldAngle();
  const bool wasActive = layout_.active;
  layout_ = input::touch::dsLayout(window.width, window.height,
                                   input::touch::dsTarget(window.width, window.height, fold));
  if (layout_.active != wasActive) {
    core::logInfo("{}",
                  core::formatMessage(messages::DsFormatChanged,
                                      layout_.active ? messages::DsFormatOn : messages::DsFormatOff,
                                      fold, window.width, window.height));
  }
}

bool DsPanel::open() const {
  return layout_.active && layout_.progress >= OpenProgress;
}

std::optional<rhi::Extent> DsPanel::gameRegion() const {
  if (!layout_.active) {
    return std::nullopt;
  }
  return rhi::Extent{.width = static_cast<std::uint32_t>(window_.width),
                     .height = static_cast<std::uint32_t>(layout_.gameHeight)};
}

void DsPanel::apply(ui::Ui& ui, input::touch::TouchControls& controls, bool touchShown,
                    PlaySession* play) {
  const bool panelPlay = open() && touchShown;
  ui.setSplit({.gameHeight = layout_.gameHeight,
               .panelTop = layout_.panelTop,
               .panelHeight = layout_.panelHeight});
  ui.setDirectionsFree(panelPlay);
  ui.setTouchFan(!layout_.active && controls.fanOpen());
  controls.setPanelMenu(panelPlay && ui.capturesInput());
  const bool home = panelPlay && play != nullptr && controls.careShown();
  controls.setPanelHome(home);
  ui.setPanelHome(DigiBuddyDocument);
  showHome(ui, home);
  panelWalks_ = panelPlay && ui.capturesInput();
  if (play != nullptr) {
    play->setPanelPlay(panelWalks_);
  }
}

void DsPanel::showHome(ui::Ui& ui, bool home) {
  if (home && !ui.isVisible(DigiBuddyDocument)) {
    ui.show(DigiBuddyDocument);
  } else if (!home && homeShown_ && ui.isVisible(DigiBuddyDocument)) {
    ui.hide(DigiBuddyDocument);
  }
  homeShown_ = home;
}

} // namespace dwe::app
