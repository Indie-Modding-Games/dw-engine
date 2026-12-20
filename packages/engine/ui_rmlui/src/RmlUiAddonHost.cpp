#include <array>
#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "RmlUiCalls.hpp"
#include "UiCore.hpp"
#include "addons/UiAddons.hpp"
#include "scripting/Scripting.hpp"

namespace dwe::ui {

core::Result<void> RmlUiAddonHost::useUiAddon(const UiAddon& addon) {
  return ui::useUiAddon(core_, addon);
}

void RmlUiAddonHost::useDefaultUi() {
  ui::useDefaultUi(core_);
}

std::string_view RmlUiAddonHost::uiAddon() const {
  return core_.addons.id;
}

std::size_t RmlUiAddonHost::uiAddonFailures() const {
  if (core_.addons.id.empty()) {
    return 0;
  }
  const std::string documents = core_.addons.id + ".";
  const std::array<std::string_view, 2> owners{documents, core_.addons.folder};
  return core_.rml.scripting->failures(owners);
}

core::Result<void> RmlUiAddonHost::addUiPlugin(const UiAddon& plugin) {
  return ui::addUiPlugin(core_, plugin);
}

void RmlUiAddonHost::removeUiPlugins() {
  ui::removeUiPlugins(core_);
}

std::vector<std::string> RmlUiAddonHost::uiPlugins() const {
  std::vector<std::string> ids;
  for (const UiPlugin& plugin : core_.addons.plugins) {
    ids.push_back(plugin.id);
  }
  return ids;
}

void RmlUiAddonHost::setAddonCommandFilter(std::function<bool(std::string_view)> filter) {
  core_.addons.commandFilter = std::move(filter);
}

} // namespace dwe::ui
