#include <UiAddonHost.hpp>

#include <array>
#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "UiCore.hpp"
#include "addons/UiAddons.hpp"
#include "scripting/Scripting.hpp"

namespace dwe::ui {

core::Result<void> UiAddonHost::useUiAddon(const UiAddon& addon) {
  return ui::useUiAddon(core_, addon);
}

void UiAddonHost::useDefaultUi() {
  ui::useDefaultUi(core_);
}

std::string_view UiAddonHost::uiAddon() const {
  return core_.addons.id;
}

std::size_t UiAddonHost::uiAddonFailures() const {
  if (core_.addons.id.empty()) {
    return 0;
  }
  const std::string documents = core_.addons.id + ".";
  const std::array<std::string_view, 2> owners{documents, core_.addons.folder};
  return core_.rml.scripting->failures(owners);
}

core::Result<void> UiAddonHost::addUiPlugin(const UiAddon& plugin) {
  return ui::addUiPlugin(core_, plugin);
}

void UiAddonHost::removeUiPlugins() {
  ui::removeUiPlugins(core_);
}

std::vector<std::string> UiAddonHost::uiPlugins() const {
  std::vector<std::string> ids;
  for (const UiPlugin& plugin : core_.addons.plugins) {
    ids.push_back(plugin.id);
  }
  return ids;
}

void UiAddonHost::setAddonCommandFilter(std::function<bool(std::string_view)> filter) {
  core_.addons.commandFilter = std::move(filter);
}

} // namespace dwe::ui
