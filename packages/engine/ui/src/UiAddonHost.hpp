#pragma once

#include <CoreError.hpp>

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::ui {

struct UiAddon;
struct UiCore;

// UI addons and plugins on the Ui (apps/docs/modding/ui-addons.md).
class UiAddonHost {
public:
  // A whole UI: its documents load, named "<id>.<screen>", and show the screens it covers; the
  // others keep the default UI's. Its code runs sandboxed: it reads the UI API, and the game takes
  // from it only the commands setAddonCommandFilter lets through. The screens shown as it switches
  // show again in it. If the addon does not suit (a plugin, another UI API, a screen the game does
  // not have) or a document cannot load, nothing changes and the error says why.
  core::Result<void> useUiAddon(const UiAddon& addon);
  // Back to the default UI: the addon's documents are unloaded.
  void useDefaultUi();
  // The id of the UI addon on, empty for the default UI.
  [[nodiscard]] std::string_view uiAddon() const;
  // How many of the scripts of the UI addon on failed while running (logged as `ui script ...`);
  // 0 for the default UI.
  [[nodiscard]] std::size_t uiAddonFailures() const;
  // A plugin: its documents load, named "<id>.<path>", and show over whichever UI is on, without
  // the focus, until removeUiPlugins. Its code runs sandboxed as a UI addon's. If it does not suit
  // (a whole UI, another UI API, already on) or a document cannot load, nothing changes and the
  // error says why.
  core::Result<void> addUiPlugin(const UiAddon& plugin);
  void removeUiPlugins();
  // The ids of the plugins on, in the order they went on.
  [[nodiscard]] std::vector<std::string> uiPlugins() const;
  // Which commands the game takes from an addon's documents (ui.send); none until it is set.
  void setAddonCommandFilter(std::function<bool(std::string_view)> filter);

protected:
  explicit UiAddonHost(UiCore& core) : core_{core} {}

private:
  UiCore& core_;
};

} // namespace dwe::ui
