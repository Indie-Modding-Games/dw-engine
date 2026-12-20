#include <UiAddonHost.hpp>

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::ui {

core::Result<void> UiAddonHost::useUiAddon(const UiAddon& addon) {
  return calls_.useUiAddon(addon);
}

void UiAddonHost::useDefaultUi() {
  calls_.useDefaultUi();
}

std::string_view UiAddonHost::uiAddon() const {
  return calls_.uiAddon();
}

std::size_t UiAddonHost::uiAddonFailures() const {
  return calls_.uiAddonFailures();
}

core::Result<void> UiAddonHost::addUiPlugin(const UiAddon& plugin) {
  return calls_.addUiPlugin(plugin);
}

void UiAddonHost::removeUiPlugins() {
  calls_.removeUiPlugins();
}

std::vector<std::string> UiAddonHost::uiPlugins() const {
  return calls_.uiPlugins();
}

void UiAddonHost::setAddonCommandFilter(std::function<bool(std::string_view)> filter) {
  calls_.setAddonCommandFilter(std::move(filter));
}

} // namespace dwe::ui
