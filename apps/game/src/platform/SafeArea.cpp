#include "SafeArea.hpp"

#include <algorithm>
#include <sstream>
#include <string>

namespace dwe::app {

void SafeArea::measure(const platform::Window& window) {
  insets_ = pretended_ ? *pretended_ : window.safeInsets();
}

void SafeArea::publish(ui::Ui& ui, bool dsOpen) const {
  ui.setSetting("safe_area.left", static_cast<double>(insets_.left));
  ui.setSetting("safe_area.top", static_cast<double>(insets_.top));
  ui.setSetting("safe_area.right", static_cast<double>(insets_.right));
  ui.setSetting("safe_area.bottom", dsOpen ? 0.0 : static_cast<double>(insets_.bottom));
}

void SafeArea::pretend(std::string_view sides) {
  std::istringstream text{std::string{sides}};
  platform::SafeInsets made;
  if (!(text >> made.left >> made.top >> made.right >> made.bottom)) {
    pretended_.reset();
    return;
  }
  pretended_ = platform::SafeInsets{.left = std::max(0, made.left),
                                    .top = std::max(0, made.top),
                                    .right = std::max(0, made.right),
                                    .bottom = std::max(0, made.bottom)};
}

} // namespace dwe::app
