#pragma once

#include <dwe/assets/map_document.hpp>
#include <dwe/ui/ui.hpp>

#include <glm/vec2.hpp>

#include <cstddef>
#include <deque>

namespace dwe::app {

// A player that walks the map on its own, turning at walls, and a partner that follows its steps.
class MinimapWalkers {
public:
  // The map must outlive this object.
  explicit MinimapWalkers(const assets::MapDocument& map);

  void tick(double seconds);
  [[nodiscard]] ui::MinimapMarker player() const;
  [[nodiscard]] ui::MinimapMarker partner() const;

private:
  [[nodiscard]] glm::vec2 direction() const;
  // Turns right, or left, or back: whichever way is open first.
  void turn();
  [[nodiscard]] bool blocked(glm::vec2 at) const;
  [[nodiscard]] glm::vec2 firstFreeCell() const;

  const assets::MapDocument* map_;
  glm::vec2 position_{0.0F};
  std::size_t heading_ = 0;
  double sinceTurn_ = 0.0;
  std::deque<glm::vec2> trail_{glm::vec2{0.0F}};
};

} // namespace dwe::app
