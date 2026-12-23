#pragma once

#include <WorldChart.hpp>

#include <glm/vec2.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "world_map.hpp"

namespace dwe::app {

// The other players of a co-op game on the world map, by their row in the list the game shares
// (WorldMapScreen::setPlayers), and the one confirm goes to.
class WorldMapFriends {
public:
  struct Spot {
    std::string place;
    glm::vec2 at{0.0F};
    // How many others stand on the same spot before it, the player himself first.
    int crowd = 0;
  };

  void set(std::vector<WorldMapPlayer> players);
  // Finds them on a chart, where the player himself stands at `here`.
  void place(const game::world_chart::WorldChart& chart, glm::vec2 here);

  [[nodiscard]] const std::vector<WorldMapPlayer>& players() const { return players_; }
  // Nothing for one on a map the chart does not have.
  [[nodiscard]] const std::optional<Spot>& spot(std::size_t row) const { return spots_[row]; }
  [[nodiscard]] std::optional<std::size_t> rowAt(std::string_view place) const;

  // The row, or the next one with none; one the map does not show picks nobody.
  void pick(std::optional<std::size_t> row);
  void unpick() { picked_.reset(); }
  [[nodiscard]] std::optional<std::size_t> picked() const { return picked_; }

private:
  std::vector<WorldMapPlayer> players_;
  std::vector<std::optional<Spot>> spots_;
  std::optional<std::size_t> picked_;
};

} // namespace dwe::app
