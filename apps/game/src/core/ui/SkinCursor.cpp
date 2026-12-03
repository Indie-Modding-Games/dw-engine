#include "SkinCursor.hpp"

#include <dwe/core/log.hpp>

#include <cstddef>
#include <span>
#include <utility>

namespace dwe::app {

std::function<void(std::optional<ui::UiCursor>)> skinCursor(platform::Platform& platform,
                                                            std::string logPrefix) {
  return [&platform, prefix = std::move(logPrefix)](std::optional<ui::UiCursor> cursor) {
    if (!cursor) {
      platform.clearColorCursor();
      return;
    }
    if (auto set = platform.setColorCursor(
            std::span<const std::byte>{cursor->image.pixels}, static_cast<int>(cursor->image.width),
            static_cast<int>(cursor->image.height), static_cast<int>(cursor->hotX),
            static_cast<int>(cursor->hotY));
        !set) {
      core::logWarning("{}: {}", prefix, set.error().message);
    }
  };
}

} // namespace dwe::app
