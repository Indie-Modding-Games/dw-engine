#pragma once

#include <ScreenSettings.hpp>
#include <Ui.hpp>
#include <VirtualFileSystem.hpp>

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "world_map.hpp"
#include "world_map/WorldMapCommands.hpp"
#include "world_map/WorldMapPainting.hpp"
#include "world_map/WorldMapStage.hpp"

namespace dwe::app {

class FieldFeature;

struct WorldMapScreenDesc {
  // Both must outlive the screen.
  ui::Ui* ui = nullptr;
  const assets::VirtualFileSystem* files = nullptr;
};

// The world map's window (world_map.hpp) on the world_map document: the map itself is its stage's
// (WorldMapStage). It also publishes, once per opening, the island painted from the layout with the
// areas the player knows and the places his map's exits lead to, for the skins that draw only that.
class WorldMapScreen {
public:
  explicit WorldMapScreen(WorldMapScreenDesc desc);

  // Opens the window over the scene; the arrival's map and doors are the scene's. False (and
  // nothing opens) when the packs have no layout, logged once.
  bool open(const FieldFeature& scene, WorldMapArrival arrival);
  void close();
  // Each frame, open or closed.
  void update(const WorldMapMoment& moment);
  [[nodiscard]] bool isOpen() const { return open_; }
  // The other players of a co-op game in free roam (#450), drawn as markers with their names; the
  // open window follows them.
  void setPlayers(const FieldFeature& scene, std::vector<WorldMapPlayer> players);

  [[nodiscard]] WorldMapStage& stage() { return stage_; }
  [[nodiscard]] const WorldMapStage& stage() const { return stage_; }
  [[nodiscard]] WorldMapCommands& commands() { return commands_; }

private:
  bool load();
  [[nodiscard]] screens::ScreenSettings settings(const FieldFeature& scene) const;
  void addPlayers(screens::ScreenSettings& out, const assets::MapTable& maps,
                  std::optional<std::size_t> here) const;

  WorldMapScreenDesc desc_;
  bool open_ = false;
  bool loadTried_ = false;
  std::optional<WorldMapLayout> layout_;
  // The last image painted; an opening that knows other areas shows it until the new one is ready.
  std::string image_;
  WorldMapPainting painting_;
  int opened_ = 0;
  WorldMapStage stage_;
  WorldMapCommands commands_{stage_};
};

} // namespace dwe::app
