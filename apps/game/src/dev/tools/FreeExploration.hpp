#pragma once

#include <CommandId.hpp>
#include <RouteTable.hpp>
#include <dwe/ui/ui.hpp>

#include <filesystem>
#include <optional>
#include <string_view>

#include "core/settings/UserSettings.hpp"
#include "field/FieldFeature.hpp"

namespace dwe::app {

// Free exploration (apps/docs/architecture/script-warps.md): a UI setting and the pause menu's
// command with the same name (true or false), off by default.
inline constexpr std::string_view FreeExplorationSetting = "free_exploration";
// The chooser's document.
inline constexpr std::string_view DestinationChoiceDocument = "destination_choice";
// What the chooser reads (destination_choice/logic.lua): the count of places, the story's place
// (from 0, or -1), and the name key and the map id of each place, by its number from 0 after the
// prefix.
inline constexpr std::string_view ExplorationPlacesSetting = "exploration_places";
inline constexpr std::string_view ExplorationStorySetting = "exploration_story";
inline constexpr std::string_view ExplorationPlaceNamePrefix = "exploration_place_name.";
inline constexpr std::string_view ExplorationPlaceMapPrefix = "exploration_place_map.";

// Whether the run starts with free exploration: --explore turns it on for the run; otherwise the
// saved setting.
[[nodiscard]] bool startFreeExploration(bool option, const std::optional<bool>& saved);

struct FreeExplorationDesc {
  ui::Ui* ui = nullptr;
  FieldFeature* scene = nullptr;
  // The player's settings, where the pause menu's choice is kept; they must outlive this.
  UserSettings* settings = nullptr;
  // Where the settings are saved; nothing for runs that must not touch them (autotests).
  std::optional<std::filesystem::path> settingsFile;
};

// Free exploration while the game runs: the pause menu's switch, and the chooser of the places a
// cell's scripts lead to when there are several (game::field::DestinationChoice).
class FreeExploration {
public:
  // Publishes the setting and gives it to the field.
  FreeExploration(FreeExplorationDesc desc, bool explore);

  static constexpr std::string_view Name = "destination_choice";
  // The chooser's answers: a place by its row, or staying here.
  static constexpr auto routes() {
    using contract::CommandId;
    using S = FreeExploration;
    return routing::commands(routing::on<CommandId::ChooseDestination>(&S::choose),
                             routing::on<CommandId::StayHere>(&S::stay));
  }
  void choose(const ui::UiValue& place);
  void stay();
  // Takes the pause menu's switch (its option route); false for any other command.
  bool handle(const ui::UiCommand& command);
  // The pause menu's switch: true or false.
  void change(const ui::UiValue& value);

  // Shows the chooser while the field waits for a choice, and hides it once answered.
  void update() const;

  // The `settings` button while the chooser is up (Escape on the keyboard): the player stays, as
  // with cancel. The chooser is modal, so the options page does not open under it.
  void pressSettings(bool pressed) const;

private:
  FreeExplorationDesc desc_;
};

} // namespace dwe::app
