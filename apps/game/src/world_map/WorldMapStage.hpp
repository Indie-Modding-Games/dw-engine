#pragma once

#include <FingerEvent.hpp>
#include <PlatformEvents.hpp>
#include <Ui.hpp>

#include <glm/vec2.hpp>

#include <cstdint>
#include <memory>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "world_map/WorldMapAtlas.hpp"
#include "world_map/WorldMapFriends.hpp"
#include "world_map/WorldMapPointer.hpp"
#include "world_map/WorldMapShow.hpp"
#include "world_map/WorldMapTour.hpp"

namespace dwe::app {

// Who opens the world map and from where.
struct WorldMapArrival {
  const std::set<std::string, std::less<>>& visited;
  std::string partner;
  // Whether the bird of the city takes the player somewhere.
  bool birdFlies = false;
  PackPlays plays;
  // The map he is on and those its exits lead to: one that the chart lacks counts as the first of
  // them it has.
  std::string_view mapId{};
  std::span<const std::string> doors{};
};

enum class WorldMapAnswer : std::uint8_t {
  Stay,
  Leave,
  // To the player of the co-op game picked on the map.
  GoToFriend,
};

// The world map from its opening to its close: the player's tour of it, by keys, pad, pointer or
// fingers, and the others on it.
class WorldMapStage {
public:
  WorldMapStage(ui::Ui& ui, const assets::VirtualFileSystem& files)
      : atlas_{files}, show_{ui, files} {}

  // False when the packs have no chart.
  bool open(WorldMapArrival arrival);
  void close();
  // Null while it is closed.
  [[nodiscard]] WorldMapTour* tour() const { return opening_ ? &opening_->tour : nullptr; }

  [[nodiscard]] const WorldMapFriends& friends() const { return friends_; }
  void setFriends(std::vector<WorldMapPlayer> players);
  // Picks a player and goes to where he is on the map; the next one with no row.
  void showFriend(std::optional<std::size_t> row);

  void use(WorldMapTool tool);
  WorldMapAnswer press(std::string_view action);
  // True for a key the search keeps for itself.
  bool handle(const platform::Event& event);
  void touch(const input::touch::FingerEvent& finger, glm::vec2 window);

  // Each frame, open or closed: closed, it gets ready to open at once.
  void update(const WorldMapMoment& moment);
  [[nodiscard]] std::span<render::Drawer* const> drawers() const { return show_.drawers(); }

private:
  // What lives from the M key to the close.
  struct Opening {
    Opening(game::world_chart::Visit from, const game::world_chart::Screen& screen,
            WorldMapNotes& notes)
        : visit{std::move(from)}, tour{visit, screen, notes} {}

    game::world_chart::Visit visit;
    WorldMapTour tour;
    WorldMapPointer pointer;
    WorldMapShow::Traveller traveller;
  };

  WorldMapAtlas atlas_;
  WorldMapNotes notes_;
  std::unique_ptr<Opening> opening_;
  WorldMapFriends friends_;
  WorldMapShow show_;
  game::world_chart::Screen screen_;
};

} // namespace dwe::app
