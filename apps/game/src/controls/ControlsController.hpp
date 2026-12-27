#pragma once

#include <CommandId.hpp>
#include <ControlRebinding.hpp>
#include <InputState.hpp>
#include <PlatformEvents.hpp>
#include <RouteTable.hpp>
#include <Ui.hpp>
#include <UiValue.hpp>

#include <optional>
#include <string>
#include <string_view>

#include "controls/ControlCapture.hpp"

namespace dwe::app {

struct UserConfig;

inline constexpr std::string_view ControlsDocument = "controls";

// The controls page (docs/architecture/controls.md, «Changing the controls»): the player's own keys
// and pad buttons over the default map, kept in the settings file. The touch controls keep theirs.
class ControlsController {
public:
  struct Deps {
    ui::Ui& ui;
    input::InputState& input;
    UserConfig& config;
  };

  static constexpr std::string_view Name = "controls";
  static constexpr auto routes() {
    using contract::CommandId;
    using C = ControlsController;
    return routing::commands(routing::on<CommandId::ControlsOpen>(&C::open),
                             routing::on<CommandId::ControlsDone>(&C::done),
                             routing::on<CommandId::ControlsCapture>(&C::capture),
                             routing::on<CommandId::ControlsCaptureCancel>(&C::cancel),
                             routing::on<CommandId::ControlsSwap>(&C::swap),
                             routing::on<CommandId::ControlsReset>(&C::reset),
                             routing::on<CommandId::ControlsResetAll>(&C::resetAll));
  }

  // Puts the settings file's controls on.
  explicit ControlsController(const Deps& deps);

  void open();
  void done();
  void capture(const ui::UiValue& target);
  void cancel();
  void swap();
  void reset(const ui::UiValue& action);
  void resetAll();

  [[nodiscard]] bool visible() const { return deps_.ui.isVisible(ControlsDocument); }
  // Escape: the notice on screen first, the page otherwise.
  void leave();

  // Each frame: the wait for a control runs out by itself.
  void advance(double nowSeconds);
  // True for an event the wait took.
  bool take(const platform::Event& event);

private:
  // The control pressed that other actions have, and the action that wants it.
  struct Taken {
    std::string action;
    input::Binding control;
  };

  void answer(const std::string& action, const input::Binding& control);
  void keep();

  Deps deps_;
  input::ControlRebinding rebinding_;
  ControlCapture capture_;
  std::optional<Taken> taken_;
};

} // namespace dwe::app
