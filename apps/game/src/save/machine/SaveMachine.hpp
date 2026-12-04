#pragma once

#include <CommandId.hpp>
#include <RouteTable.hpp>
#include <dwe/assets/digimon_table.hpp>
#include <dwe/assets/map_table.hpp>
#include <dwe/session/battle_adapter.hpp>
#include <dwe/session/battle_registry.hpp>
#include <dwe/session/city_adapter.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/story_scenes.hpp>
#include <dwe/ui/ui.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "save/machine/SaveMachineFlow.hpp"
#include "shown_document.hpp"

namespace dwe::app {

// save_machine(""): opens the save machine as script routine 48 does, from a route or the console.
inline constexpr std::string_view SaveMachineCommand = "save_machine";

inline constexpr std::string_view SaveMachineDocument = "save_machine";

// The save machine of the field (apps/docs/architecture/save-and-load.md, 3.7), opened by script
// routine 48 (script_interp.c, main_menu.c: openSaveMachine and tickSaveMachine): the partner's
// registration for versus battles and the save, in the boxes of the save_machine document. Its
// menus are SaveMachineFlow's; this object shows them and takes the document's answers. The field
// and the game time wait while it is open.
class SaveMachine {
public:
  struct Desc {
    session::GameSession* session = nullptr;
    ui::Ui* ui = nullptr;
    // The partner's fighter (its stats and moves) and the registry it is registered in.
    session::BattleAdapter* battle = nullptr;
    session::BattleRegistry* registry = nullptr;
    // The names of the species, for the boxes; may be null.
    const assets::DigimonTable* species = nullptr;
    // For the ending's save: the File City screen it continues on, the maps that name it and the
    // record it gives (story_scenes.ending); each may be null.
    const session::CityAdapter* city = nullptr;
    const assets::MapTable* maps = nullptr;
    const session::StoryScenes* scenes = nullptr;
  };

  // Everything in `desc` must outlive the machine.
  explicit SaveMachine(const Desc& desc);

  // Whether the machine's boxes are on screen.
  [[nodiscard]] bool active() const { return flow_.active(); }

  // While a care scene holds the field (GameSession::savesWait, a dwe safety rule) either opening
  // waits, the field and its scene running on, and tick opens the machine once the scene ends; the
  // script that opened it waits for takeClosed as always.
  void open();
  // Script routine 54 (main_menu.c: gameClearSave): the game is finished, the ending's record
  // given, and the save's question asked; with no slot the machine closes at once.
  void openClearSave();

  static constexpr std::string_view Name = "save_machine";
  // The document's answers while the machine is on screen: save_machine_choose with the row and
  // save_machine_cancel.
  static constexpr auto routes() {
    using contract::CommandId;
    using S = SaveMachine;
    return routing::commands(
        routing::on<CommandId::SaveMachineChoose>(&S::choose, routing::when<&S::active>),
        routing::on<CommandId::SaveMachineCancel>(&S::cancel, routing::when<&S::active>));
  }
  void choose(const ui::UiValue& row);
  void cancel();
  // Counts the original's frames, 20 a second, for the notice that closes by itself; opens a
  // waiting machine once the care scene is over.
  void tick(double seconds);
  // Whether the machine closed since the last call: the script that opened it goes on.
  [[nodiscard]] bool takeClosed();

private:
  enum class Opening : std::uint8_t { None, Machine, ClearSave };

  // Whether `opening` must wait for a care scene; it is then the one that waits.
  bool waitsForCare(Opening opening);
  [[nodiscard]] SaveMachineFacts facts() const;
  // Where the ending's save continues: the map of getFileCityTopMap, if the maps name it.
  [[nodiscard]] std::optional<std::string> clearedMap() const;
  void publish();
  void follow();

  Desc desc_;
  SaveMachineFlow flow_;
  double frameSeconds_ = 0.0;
  // Hidden with the machine too: a game ended over the open machine leaves no box behind.
  ShownDocument document_;
  bool closed_ = false;
  Opening waiting_ = Opening::None;
};

} // namespace dwe::app
