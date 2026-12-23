#pragma once

#include <string_view>

namespace dwe::assets {
class VirtualFileSystem;
}

namespace dwe::ui {
class UiFrame;
}

namespace dwe::app {

// options.available.<name>: whether the content an option switches is installed, for the options
// that need a pack of their own (options.available in ui/api/options.lua).
inline constexpr std::string_view OptionsAvailablePrefix = "options.available.";

void publishOptionContents(ui::UiFrame& ui, const assets::VirtualFileSystem& files);

} // namespace dwe::app
