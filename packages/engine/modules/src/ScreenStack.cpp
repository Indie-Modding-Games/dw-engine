#include <ScreenStack.hpp>

#include <algorithm>

namespace dwe::modules {

void ScreenStack::push(FeatureScreen& screen) {
  remove(screen);
  screens_.push_back(&screen);
}

void ScreenStack::remove(const FeatureScreen& screen) {
  std::erase(screens_, &screen);
}

FeatureScreen* ScreenStack::top() const {
  return screens_.empty() ? nullptr : screens_.back();
}

bool ScreenStack::contains(const FeatureScreen& screen) const {
  return std::ranges::contains(screens_, &screen);
}

void ScreenStack::press(const input::InputState& input) const {
  if (FeatureScreen* screen = top()) {
    screen->press(input);
  }
}

} // namespace dwe::modules
