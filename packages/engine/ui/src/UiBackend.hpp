#pragma once

#include <UiAddonHost.hpp>
#include <UiFrameCalls.hpp>
#include <UiHudFeed.hpp>
#include <UiInspection.hpp>
#include <UiLookCalls.hpp>
#include <UiScreens.hpp>

namespace dwe::ui {

// What draws and runs the Ui's screens behind its facets
// (apps/docs/architecture/modules.md#ui-backend). It has the shape of the C table of
// dwe_ui_backend.h: the backend starts when it is made and stops when it is destroyed, and in
// between each facet of the Ui forwards to its group of calls. The RmlUi + Lua backend (ui_rmlui)
// is the one there is.
class Backend {
public:
  Backend() = default;
  Backend(const Backend&) = delete;
  Backend& operator=(const Backend&) = delete;
  Backend(Backend&&) = delete;
  Backend& operator=(Backend&&) = delete;
  virtual ~Backend() = default;

  [[nodiscard]] virtual FrameCalls& frame() = 0;
  [[nodiscard]] virtual ScreenCalls& screens() = 0;
  [[nodiscard]] virtual LookCalls& look() = 0;
  [[nodiscard]] virtual HudFeedCalls& hudFeed() = 0;
  [[nodiscard]] virtual AddonCalls& addons() = 0;
  [[nodiscard]] virtual InspectionCalls& inspection() = 0;
};

} // namespace dwe::ui
