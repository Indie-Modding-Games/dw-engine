#pragma once

#include <CommandId.hpp>
#include <CommandRouter.hpp>
#include <CoreError.hpp>
#include <RouteTable.hpp>
#include <ScriptVm.hpp>
#include <Ui.hpp>

#include <string_view>

#include "controls/ControlsController.hpp"
#include "ds_panel/ds_panel_command_context.hpp"
#include "tamer_look/TamerLookController.hpp"
#include "touch_hud/TouchLayoutController.hpp"

namespace dwe::input {
class InputState;
}

namespace dwe::app {

template <class Play>
class AppFlow;
class PlaySession;
using PlayFlow = AppFlow<PlaySession>;

class UiShell;

// The DS panel's own buttons: Select, and the developer menu over a game.
class DsPanelController {
public:
  struct Deps {
    ui::Ui& ui;
    input::InputState& input;
    const PlayFlow& flow;
  };

  static constexpr std::string_view Name = "ds_panel";
  static constexpr auto routes() {
    using contract::CommandId;
    using C = DsPanelController;
    return routing::commands(routing::on<CommandId::DsSelect>(&C::select),
                             routing::on<CommandId::OpenDevMenu>(&C::openDevMenu));
  }

  explicit DsPanelController(const Deps& deps) : deps_{deps} {}
  void select();
  void openDevMenu();

private:
  [[nodiscard]] DsPanelCommandContext context() const;

  Deps deps_;
};

// The developer menu's console line, only while that menu is open over a game and only the commands
// the menu offers.
class DevMenuLineController {
public:
  struct Deps {
    script::ScriptVm& scripts;
    const PlayFlow& flow;
  };

  static constexpr std::string_view Name = "dev_menu_line";
  static constexpr auto routes() {
    return routing::commands(
        routing::on<contract::CommandId::DevMenuRun>(&DevMenuLineController::run));
  }

  explicit DevMenuLineController(const Deps& deps) : deps_{deps} {}
  void run(const ui::UiValue& line);

private:
  Deps deps_;
};

// The options page's reload of the interface addon in use.
class UiAddonReloadController {
public:
  static constexpr std::string_view Name = "ui_addon_reload";
  static constexpr auto routes() {
    return routing::commands(
        routing::on<contract::CommandId::UiAddonReload>(&UiAddonReloadController::reload));
  }

  explicit UiAddonReloadController(UiShell& ui) : ui_{&ui} {}
  void reload();

private:
  UiShell* ui_;
};

// The app's tool commands, each with its controller, routed for the whole run.
struct ToolCommands {
  core::Result<void> addRoutes(routing::CommandRouter& router);

  DsPanelController dsPanel;
  DevMenuLineController devMenuLine;
  UiAddonReloadController addonReload;
  TouchLayoutController touchLayout;
  TamerLookController tamerLook;
  ControlsController controls;
};

} // namespace dwe::app
