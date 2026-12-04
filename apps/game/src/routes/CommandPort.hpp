#pragma once

#include <CommandId.hpp>
#include <dwe/ui/ui.hpp>

#include <string>

namespace dwe::app {

// A part of the game that takes some of the contract's commands while it is up: the co-op lobby,
// the online rooms, the co-op play, the versus screens and the battle. The routes ask takes()
// first; a command it does not take goes on to the next taker.
class CommandPort {
public:
  class Null;

  CommandPort() = default;
  CommandPort(const CommandPort&) = delete;
  CommandPort& operator=(const CommandPort&) = delete;
  CommandPort(CommandPort&&) = delete;
  CommandPort& operator=(CommandPort&&) = delete;
  virtual ~CommandPort() = default;

  [[nodiscard]] virtual bool takes(contract::CommandId id) const = 0;
  virtual void act(contract::CommandId id, const ui::UiValue& value) = 0;
};

// Without the part its commands are taken by nothing.
class CommandPort::Null final : public CommandPort {
public:
  [[nodiscard]] bool takes(contract::CommandId /*id*/) const override { return false; }
  void act(contract::CommandId /*id*/, const ui::UiValue& /*value*/) override {}
};

// The command a port's act() was given, as the screens' handle() take it.
[[nodiscard]] inline ui::UiCommand commandOf(contract::CommandId id, const ui::UiValue& value) {
  return ui::UiCommand{.name = std::string{contract::commandName(id)}, .value = value};
}

// A part whose screens take their commands by name (handle()): act() hands each one over.
class HandledCommandPort : public CommandPort {
public:
  void act(contract::CommandId id, const ui::UiValue& value) final {
    static_cast<void>(handle(commandOf(id, value)));
  }
  virtual bool handle(const ui::UiCommand& command) = 0;
};

} // namespace dwe::app
