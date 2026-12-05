#include "state/TickPresses.hpp"

#include <algorithm>

namespace dwe::input {

void TickPresses::note(const ActionMap& map, const Binding& changed, bool byMouse) {
  for (const ActionMap::Entry& entry : map.entries()) {
    if (std::ranges::contains(entry.bindings, changed)) {
      pressed_.insert(entry.action);
      (byMouse ? clicked_ : keyOrPad_).insert(entry.action);
    }
  }
}

void TickPresses::clear() {
  pressed_.clear();
  clicked_.clear();
  keyOrPad_.clear();
}

bool TickPresses::pressed(std::string_view action) const {
  return pressed_.contains(std::string{action});
}

bool TickPresses::clicked(std::string_view action) const {
  return clicked_.contains(std::string{action});
}

bool TickPresses::byKeyOrPad(std::string_view action) const {
  return keyOrPad_.contains(std::string{action});
}

} // namespace dwe::input
