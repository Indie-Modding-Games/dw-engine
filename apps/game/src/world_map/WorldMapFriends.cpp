#include "world_map/WorldMapFriends.hpp"

#include <algorithm>
#include <utility>

namespace dwe::app {

void WorldMapFriends::set(std::vector<WorldMapPlayer> players) {
  players_ = std::move(players);
  spots_.assign(players_.size(), std::nullopt);
  if (picked_ && *picked_ >= players_.size()) {
    picked_.reset();
  }
}

void WorldMapFriends::place(const game::world_chart::WorldChart& chart, glm::vec2 here) {
  spots_.clear();
  for (const WorldMapPlayer& player : players_) {
    const auto* map = chart.spotOf(player.mapId);
    if (map == nullptr) {
      spots_.emplace_back(std::nullopt);
      continue;
    }
    const auto before = std::ranges::count_if(
        spots_, [&](const std::optional<Spot>& spot) { return spot && spot->at == map->at; });
    spots_.emplace_back(Spot{.place = map->place,
                             .at = map->at,
                             .crowd = static_cast<int>(before) + (map->at == here ? 1 : 0)});
  }
}

std::optional<std::size_t> WorldMapFriends::rowAt(std::string_view place) const {
  const auto found = std::ranges::find_if(
      spots_, [&](const std::optional<Spot>& spot) { return spot && spot->place == place; });
  return found != spots_.end()
             ? std::optional{static_cast<std::size_t>(std::distance(spots_.begin(), found))}
             : std::nullopt;
}

void WorldMapFriends::pick(std::optional<std::size_t> row) {
  if (row) {
    picked_ = *row < spots_.size() && spots_[*row] ? row : std::nullopt;
    return;
  }
  const std::size_t first = picked_ ? *picked_ + 1 : 0;
  for (std::size_t i = 0; i < players_.size(); ++i) {
    const std::size_t next = (first + i) % players_.size();
    if (spots_[next]) {
      picked_ = next;
      return;
    }
  }
}

} // namespace dwe::app
