#include "core/ui/UiDocuments.hpp"

#include <UiAddon.hpp>

namespace dwe::app {

core::Result<void> loadDocuments(ui::Ui& ui, const assets::VirtualFileSystem& files) {
  if (!ui.takesDocuments()) {
    return {};
  }
  auto defaultUi = ui::readUiAddon(files, ui::DefaultUiFolder);
  if (!defaultUi) {
    return std::unexpected{defaultUi.error()};
  }
  if (auto compatible = ui::checkUiApi(*defaultUi); !compatible) {
    return compatible;
  }
  for (const auto& [screen, document] : defaultUi->screens) {
    if (auto loaded = ui.loadDocument(screen, document); !loaded) {
      return loaded;
    }
  }
  // Warns about a skin's classes for a document the game does not load.
  static_cast<void>(ui.checkSkinDocuments());
  return {};
}

} // namespace dwe::app
