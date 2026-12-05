#pragma once

#include <CoreError.hpp>
#include <UiAddonHost.hpp>
#include <UiConstants.hpp>
#include <UiDesc.hpp>
#include <UiDocumentNames.hpp>
#include <UiFrame.hpp>
#include <UiHudFeed.hpp>
#include <UiInspection.hpp>
#include <UiLook.hpp>
#include <UiScreens.hpp>

#include <memory>

namespace dwe::ui {

struct UiAddon;
struct UiCore;

// The game's UI: RmlUi documents (RML and RCSS) with their logic in sandboxed Lua, a menu opened
// with the `menu` action, and the HUD with the minimap. There may be one Ui at a time, because
// RmlUi's state is global. Its calls come in facets, one per responsibility: the screens and their
// documents (UiScreens), the UI addons (UiAddonHost), the look (UiLook), the HUD's feed
// (UiHudFeed), the frame's exchange with the app (UiFrame) and the questions about the elements
// (UiInspection).
//
// Per frame the app: passes every platform event to handleEvent (and keeps from the game those it
// takes); calls tick once per logic tick, before the game's own tick, and skips the game's input
// while capturesInput(); applies takeCommands(); updates the minimap markers; and draws.
class Ui : public UiScreens,
           public UiAddonHost,
           public UiLook,
           public UiHudFeed,
           public UiFrame,
           public UiInspection {
public:
  static core::Result<std::unique_ptr<Ui>> create(const UiDesc& desc);

  Ui(const Ui&) = delete;
  Ui& operator=(const Ui&) = delete;
  Ui(Ui&&) = delete;
  Ui& operator=(Ui&&) = delete;
  ~Ui();

private:
  explicit Ui(std::unique_ptr<UiCore> core);

  std::unique_ptr<UiCore> core_;
};

} // namespace dwe::ui
