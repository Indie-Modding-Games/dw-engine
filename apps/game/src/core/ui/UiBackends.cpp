#include "core/ui/UiBackends.hpp"

#include <UiAddon.hpp>
#include <VirtualFileSystem.hpp>

#include <algorithm>

#include "core/skins/UiAddonSetting.hpp"

namespace dwe::app {
namespace {

std::optional<ui::UiAddon> startAddon(const assets::VirtualFileSystem& files,
                                      const std::string& id) {
  if (id == ui::DefaultUiId) {
    auto addon = ui::readUiAddon(files, ui::DefaultUiFolder);
    return addon ? std::optional{std::move(*addon)} : std::nullopt;
  }
  for (ui::FoundUiAddon& found : ui::findUiAddons(files)) {
    if (found.addon && found.addon->id == id) {
      return std::move(*found.addon);
    }
  }
  return std::nullopt;
}

} // namespace

ui::BackendWish startUiBackend(const assets::VirtualFileSystem& files, bool safe,
                               const std::optional<std::string>& savedAddon) {
  if (safe) {
    return {};
  }
  const std::optional<ui::UiAddon> addon = startAddon(files, startUiAddon(safe, savedAddon));
  if (!addon || addon->backend.empty()) {
    return {};
  }
  ui::BackendWish wish = ui::backendWishOf(files, *addon);
  wish.plugins = DWE_UI_PLUGINS != 0;
  return wish;
}

} // namespace dwe::app
