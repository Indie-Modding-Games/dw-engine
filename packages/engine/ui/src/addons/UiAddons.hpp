#pragma once

#include <dwe/core/error.hpp>
#include <dwe/ui/ui_addon.hpp>

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::ui {

struct UiCore;

// A plugin on (Ui::addUiPlugin): its id, folder and the names of its documents.
struct UiPlugin {
  std::string id;
  std::string folder;
  std::vector<std::string> documents;
};

// The UI addon on (Ui::useUiAddon), empty for the default UI, and the folder its code runs from;
// the plugins on; and which commands the game takes from an addon's documents
// (Ui::setAddonCommandFilter).
struct UiAddons {
  std::string id;
  std::string folder;
  std::vector<UiPlugin> plugins;
  std::function<bool(std::string_view)> commandFilter;
};

// Shows the addon's documents, named "<addon>.<screen>", in place of the ones the current UI shows
// those screens with; the screens it leaves go back to the default UI's.
core::Result<void> useUiAddon(UiCore& ui, const UiAddon& addon);
// Back to the default UI's documents, if an addon is on.
void useDefaultUi(UiCore& ui);
// Shows a plugin's documents over whichever UI is on, without the focus.
core::Result<void> addUiPlugin(UiCore& ui, const UiAddon& addon);
void removeUiPlugins(UiCore& ui);

} // namespace dwe::ui
