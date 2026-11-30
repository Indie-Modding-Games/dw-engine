#pragma once

#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/render/renderer.hpp>

#include <optional>

#include "touch_icon_catalog.hpp"

namespace dwe::app::touch {

// Loads the concept's pictures and cuts each skin's own out of its sheet (touch_icon_sheets.hpp);
// none when the concept's cannot be read.
[[nodiscard]] std::optional<TouchIconCatalog>
loadTouchIcons(render::Renderer& renderer, const assets::VirtualFileSystem& files);

} // namespace dwe::app::touch
