#pragma once

#include <CoreError.hpp>
#include <Ui.hpp>
#include <VirtualFileSystem.hpp>

namespace dwe::app {

// Loads the default UI: the document of every screen its ui/addon.yaml names, under the screen's
// name (ui/dev_assets, which DevAssetsBanner loads itself, is not a screen). A UI whose ui_api does
// not take this engine's UI API is refused before any document loads. A backend with screens of its
// own (UiScreens::takesDocuments) gets none.
core::Result<void> loadDocuments(ui::Ui& ui, const assets::VirtualFileSystem& files);

} // namespace dwe::app
