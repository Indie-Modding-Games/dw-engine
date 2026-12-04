#pragma once

#include <CoreError.hpp>
#include <Ui.hpp>
#include <dwe/assets/virtual_file_system.hpp>

namespace dwe::app {

// Loads the default UI: the document of every screen its ui/addon.yaml names, under the screen's
// name (ui/dev_assets, which DevAssetsBanner loads itself, is not a screen).
core::Result<void> loadDocuments(ui::Ui& ui, const assets::VirtualFileSystem& files);

} // namespace dwe::app
