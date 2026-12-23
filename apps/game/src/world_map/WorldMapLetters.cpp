#include "world_map/WorldMapLetters.hpp"

#include <algorithm>

namespace dwe::app {

void WorldMapLetters::step(int columns) {
  if (held_) {
    at_ = rowMoved(at_, columns, all_.size());
  }
}

std::string WorldMapLetters::current() const {
  return at_ < all_.size() ? all_[at_] : std::string{};
}

std::size_t rowMoved(std::size_t from, int by, std::size_t count) {
  const int last = std::max(static_cast<int>(count) - 1, 0);
  return static_cast<std::size_t>(std::clamp(static_cast<int>(from) + by, 0, last));
}

} // namespace dwe::app
