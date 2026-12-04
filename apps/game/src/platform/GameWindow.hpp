#pragma once

#include <CoreError.hpp>
#include <PlatformWindow.hpp>

namespace dwe::app {

struct Options;

// The game's window at the options' size; a window that cannot open logs why.
[[nodiscard]] core::Result<platform::Window> openGameWindow(const Options& options);

} // namespace dwe::app
