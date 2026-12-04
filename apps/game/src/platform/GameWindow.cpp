#include "platform/GameWindow.hpp"

#include <dwe/core/log.hpp>

#include "options.hpp"

namespace dwe::app {

core::Result<platform::Window> openGameWindow(const Options& options) {
  auto window =
      platform::Window::create({.title = "dwe", .width = options.width, .height = options.height});
  if (!window) {
    core::logError("{}", window.error().message);
  }
  return window;
}

} // namespace dwe::app
