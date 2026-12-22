#include <CoreLog.hpp>
#include <UiAddon.hpp>

#include <array>
#include <format>

#include "table/TableCalls.hpp"

namespace dwe::ui {
namespace {

constexpr std::uint32_t ErrorBytes = 256;

core::Result<void> failed(std::string message) {
  return std::unexpected{core::Error{std::move(message)}};
}

} // namespace

std::optional<std::uint32_t> TableScreens::known(std::string_view screen) {
  const std::optional<std::uint32_t> index = link_->contractScreens->index(screen);
  if (!index && unseen_.emplace(screen).second) {
    core::logWarning("ui: the contract has no screen {}, so the backend does not show it", screen);
  }
  return index;
}

void TableScreens::showScreen(std::string_view screen, bool modal, const UiArguments& arguments) {
  if (const std::optional<std::uint32_t> index = known(screen)) {
    const std::vector<dwe_ui_field> fields =
        link_->crossing->argumentFields(link_->store->keys(), *index, arguments);
    std::ignore = link_->screens().open(link_->backend(), *index, modal ? 1 : 0, fields.data(),
                                        static_cast<std::uint32_t>(fields.size()));
  }
}

void TableScreens::hideScreen(std::string_view screen) {
  if (const std::optional<std::uint32_t> index = link_->contractScreens->index(screen)) {
    link_->screens().close(link_->backend(), *index);
  }
}

bool TableScreens::isScreenOpen(std::string_view screen) const {
  const std::optional<std::uint32_t> index = link_->contractScreens->index(screen);
  return index && link_->screens().is_open(link_->backend(), *index) != 0;
}

void TableScreens::mapScreen(std::string_view screen, std::string_view document) {
  documents_.insert_or_assign(std::string{screen}, std::string{document});
}

void TableScreens::clearScreenMap() {
  documents_.clear();
}

std::string_view TableScreens::screenDocument(std::string_view screen) const {
  const auto found = documents_.find(screen);
  return found == documents_.end() ? screen : std::string_view{found->second};
}

void TableScreens::setMenuDocument(std::string_view name) {
  const std::optional<std::uint32_t> index = name.empty() ? std::nullopt : known(name);
  link_->input.setMenuOpens(index.has_value());
  link_->screens().set_menu_screen(link_->backend(), index.value_or(DWE_UI_NO_SCREEN));
}

void TableScreens::setMenuShut(bool shut) {
  link_->screens().set_menu_shut(link_->backend(), shut ? 1 : 0);
}

void TableScreens::reloadChanged() {
  if (const dwe_ui_dev_api* dev = link_->api().dev; dev != nullptr && dev->reload_changed) {
    dev->reload_changed(link_->backend());
  }
}

core::Result<void> TableScreens::callScript(std::string_view document, std::string_view function,
                                            std::span<const std::string> arguments) {
  const dwe_ui_dev_api* dev = link_->api().dev;
  if (dev == nullptr || dev->eval == nullptr) {
    return failed("the backend runs no scripts from the host");
  }
  const std::string screen{document};
  const std::string name{function};
  const std::string argument = arguments.empty() ? std::string{} : arguments.front();
  std::array<char, ErrorBytes> error{};
  if (dev->eval(link_->backend(), screen.c_str(), name.c_str(), argument.c_str(), error.data(),
                ErrorBytes) == 0) {
    return failed(error.data());
  }
  return {};
}

core::Result<void> TableAddons::useUiAddon(const UiAddon& addon) {
  const dwe_ui_addon_api* addons = link_->api().addons;
  if (addons == nullptr) {
    if (!addon.backend.empty() && addon.backend == link_->choice) {
      addon_ = addon.id;
      return {};
    }
    return failed(std::format("the backend takes no community UIs; {} is left out", addon.id));
  }
  std::array<char, ErrorBytes> error{};
  if (addons->use(link_->backend(), addon.folder.data(),
                  static_cast<std::uint32_t>(addon.folder.size()), error.data(), ErrorBytes) == 0) {
    return failed(error.data());
  }
  addon_ = addon.id;
  return {};
}

void TableAddons::useDefaultUi() {
  if (const dwe_ui_addon_api* addons = link_->api().addons; addons != nullptr) {
    addons->use_default(link_->backend());
  }
  addon_.clear();
}

core::Result<void> TableAddons::addUiPlugin(const UiAddon& plugin) {
  return failed(std::format("the backend takes no plugins; {} is left out", plugin.id));
}

void TableAddons::setAddonCommandFilter(std::function<bool(std::string_view)> filter) {
  link_->store->outbox().setAddonFilter(std::move(filter));
}

} // namespace dwe::ui
