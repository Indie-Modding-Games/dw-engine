#pragma once

#include <dwe/platform/window.hpp>

#include <optional>
#include <string>

namespace dwe::app::first_run {

// Opens the system's file dialog for a disc image unless one is open; `imageFilter` names the disc
// images in its list of file kinds.
void openFileDialog(platform::Window& window, const std::string& imageFilter);

// The file the dialog picked since the last call, if any.
[[nodiscard]] std::optional<std::string> takePickedFile();

} // namespace dwe::app::first_run
