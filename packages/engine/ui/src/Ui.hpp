#pragma once

#include <UiAddonHost.hpp>
#include <UiBackendEntry.hpp>
#include <UiDesc.hpp>
#include <UiFrame.hpp>
#include <UiHudFeed.hpp>
#include <UiInspection.hpp>
#include <UiLook.hpp>
#include <UiScreens.hpp>

#include <memory>

namespace dwe::ui {

class UiBackendHost;

// The game's UI: its screens, a menu opened with the `menu` action, and the HUD with the minimap,
// drawn and run by a backend (UiBackend.hpp; the RmlUi + Lua one makes the Ui: ui_rmlui's
// RmlUiBackend::createUi). Its calls come in facets, one per responsibility: the screens and their
// documents (UiScreens), the UI addons (UiAddonHost), the look (UiLook), the HUD's feed
// (UiHudFeed), the frame's exchange with the app (UiFrame) and the questions about the elements
// (UiInspection). Each facet forwards to the backend's group of calls of the same name.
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
  // A backend over its host (createUi), which goes after it.
  Ui(std::unique_ptr<UiBackendHost> host, std::unique_ptr<Backend> backend);

  Ui(const Ui&) = delete;
  Ui& operator=(const Ui&) = delete;
  Ui(Ui&&) = delete;
  Ui& operator=(Ui&&) = delete;
  ~Ui();

  // The backend behind the facets, for the backend's own tests and tools.
  [[nodiscard]] Backend& backend() const { return *backend_; }

private:
  std::unique_ptr<UiBackendHost> host_;
  std::unique_ptr<Backend> backend_;
};

// The Ui over the backend create makes, with the host built from desc.
Result<std::unique_ptr<Ui>> createUi(const UiDesc& desc, const BackendCreate& create);

} // namespace dwe::ui
