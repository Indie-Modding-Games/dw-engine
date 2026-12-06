#pragma once

#include <CommandId.hpp>
#include <CommandRouter.hpp>
#include <CoreError.hpp>
#include <DigimonTable.hpp>
#include <RouteTable.hpp>
#include <ScreenSettings.hpp>
#include <Ui.hpp>

#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::app {

inline constexpr std::string_view DevMenuDocument = "dev_menu";

// One entry of a list the developer menu offers: what its console line names and the text key of
// its name (from the player's packs, so no name lives in the code).
struct DevMenuEntry {
  std::string id;
  std::string nameKey;
  // The text key that shows the name ({name}) with what tells the entry apart from another of the
  // same name, and its {number} when that is not enough; empty for the name alone.
  std::string formKey{};
  int formNumber = 0;
};

// The text keys of a species copy another species shares its name with: a map character's, whose
// own model walks, and a story scene's, whose model has only the scene's clips; the numbered ones
// when several copies of a name are of one kind.
inline constexpr std::string_view MapCopyKey = "dev_menu.map_copy";
inline constexpr std::string_view SceneCopyKey = "dev_menu.scene_copy";
inline constexpr std::string_view MapCopyNumberKey = "dev_menu.map_copy_number";
inline constexpr std::string_view SceneCopyNumberKey = "dev_menu.scene_copy_number";

// The text key of a species' name, by its id.
using SpeciesNameKey = std::function<std::string(std::string_view)>;

// The evolve page's entries for `targets`. Of the targets that share a name in the table, the
// first in it (the partner form) shows the name alone and each other is marked as a map or a scene
// copy, as `walksOnItsOwn` says of its own model, numbered in the table's order when its kind
// repeats.
[[nodiscard]] std::vector<DevMenuEntry>
devMenuSpecies(std::span<const std::string> targets, const assets::DigimonTable& table,
               const SpeciesNameKey& nameKey,
               const std::function<bool(std::string_view)>& walksOnItsOwn);

// The lists the developer menu picks from: the items to give, the species to evolve to and the
// maps the adventure has visited, to warp to.
struct DevMenuLists {
  std::vector<DevMenuEntry> items;
  std::vector<DevMenuEntry> species;
  std::vector<DevMenuEntry> maps;
  // Whether a game is played (dev_menu.game): over the title only its settings page is offered.
  bool game = true;
};

// The developer menu (apps/docs/modules/apps/game.md, «Developer tools»): F2 opens it over a
// game while the developer tools option is on. Its pages run the console's commands (give items,
// money, the clock's speed, the partner's stats and care, evolve, learn every technique, warp)
// through the dev_menu_run command (dev_tools.hpp), and saves with the game menu's own quick_save.
// The field and the game time wait while it is open.
class DevMenuScreen {
public:
  explicit DevMenuScreen(ui::Ui& ui) : ui_(&ui) {}

  [[nodiscard]] bool isOpen() const;
  // Opens it with the lists to pick from, published once as dev_menu.<list>.count and
  // dev_menu.<list>.<n>.id/.name (lists items, species and maps).
  void open(const DevMenuLists& lists);
  void close();

  static constexpr std::string_view Name = "dev_menu";
  static constexpr auto routes() {
    return routing::commands(routing::on<contract::CommandId::DevMenuClose>(&DevMenuScreen::close));
  }
  core::Result<void> addRoutes(auto& router) { return router.add(*this); }

private:
  ui::Ui* ui_;
};

// The settings that publish the lists (open() sends them; tests read them).
[[nodiscard]] screens::ScreenSettings devMenuSettings(const DevMenuLists& lists);

} // namespace dwe::app
