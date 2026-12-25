#pragma once

#include <CommandId.hpp>
#include <CommandRouter.hpp>
#include <CoreError.hpp>
#include <RouteTable.hpp>
#include <ScreenStack.hpp>
#include <Ui.hpp>

#include <cstdint>
#include <string_view>

#include "commands/ScreenTargets.hpp"
#include "commands/SharedCommandTargets.hpp"

namespace dwe::app {

// The order dialog_answer's targets are asked in after the top screen: the sleep's save question,
// the gym's question between two sessions, the game's own questions (the lock notice, to title,
// quit), the title's save dialog.
enum class DialogAnswerOrder : std::uint8_t { Sleep, Gym, Play, Title };
// open_menu: the game's walking gate (it keeps the menu shut or gets it ready), then the display
// that shows it.
enum class MenuButtonOrder : std::uint8_t { Play, Display };
// quit: the game's "save first?" question, then the app's close.
enum class QuitOrder : std::uint8_t { Play, App };
// The story's and naming's commands: the opening's questions, then the game's story box and naming
// box.
enum class StoryOrder : std::uint8_t { Interview, Play };

class DialogAnswerController {
public:
  static constexpr std::string_view Name = "dialog_answer";
  static constexpr auto routes() {
    return routing::commands(
        routing::on<contract::CommandId::DialogAnswer>(&DialogAnswerController::answer));
  }

  explicit DialogAnswerController(const modules::ScreenStack& screens) : targets_{screens} {}
  void answer(const ui::UiValue& value);
  [[nodiscard]] ScreenTargets<DialogAnswerTarget, DialogAnswerOrder>& targets() { return targets_; }

private:
  ScreenTargets<DialogAnswerTarget, DialogAnswerOrder> targets_;
};

class MenuButtonController {
public:
  static constexpr std::string_view Name = "menu_button";
  static constexpr auto routes() {
    return routing::commands(
        routing::on<contract::CommandId::OpenMenu>(&MenuButtonController::press));
  }

  explicit MenuButtonController(const modules::ScreenStack& screens) : targets_{screens} {}
  void press();
  [[nodiscard]] ScreenTargets<MenuButtonTarget, MenuButtonOrder>& targets() { return targets_; }

private:
  ScreenTargets<MenuButtonTarget, MenuButtonOrder> targets_;
};

class QuitController {
public:
  static constexpr std::string_view Name = "quit";
  static constexpr auto routes() {
    return routing::commands(routing::on<contract::CommandId::Quit>(&QuitController::quit));
  }

  explicit QuitController(const modules::ScreenStack& screens) : targets_{screens} {}
  void quit();
  [[nodiscard]] ScreenTargets<QuitTarget, QuitOrder>& targets() { return targets_; }

private:
  ScreenTargets<QuitTarget, QuitOrder> targets_;
};

class StoryController {
public:
  static constexpr std::string_view Name = "story";
  static constexpr auto routes() {
    using contract::CommandId;
    using C = StoryController;
    using routing::on;
    return routing::commands(
        on<CommandId::StoryAdvance>(&C::advance), on<CommandId::StoryChoose>(&C::choose),
        on<CommandId::StoryCancel>(&C::cancel), on<CommandId::NamingWrite>(&C::write),
        on<CommandId::NamingErase>(&C::erase), on<CommandId::NamingAccept>(&C::accept));
  }

  explicit StoryController(const modules::ScreenStack& screens) : targets_{screens} {}
  void advance() { press({.key = StoryKey::Advance, .option = {}}); }
  void choose(const ui::UiValue& option) { press({.key = StoryKey::Choose, .option = option}); }
  void cancel() { press({.key = StoryKey::Cancel, .option = {}}); }
  void write(const ui::UiValue& text);
  void erase() {
    ask(contract::CommandId::NamingErase, {.text = {}, .erase = true, .accept = false});
  }
  void accept() {
    ask(contract::CommandId::NamingAccept, {.text = {}, .erase = false, .accept = true});
  }
  [[nodiscard]] ScreenTargets<StoryTarget, StoryOrder>& targets() { return targets_; }

private:
  void press(const StoryPress& press);
  void ask(contract::CommandId id, const NamingAsk& naming);

  ScreenTargets<StoryTarget, StoryOrder> targets_;
};

// The commands several screens answer, each with one controller that asks the top screen and then
// its targets in a fixed order (apps/docs/architecture/ui.md#shared-commands).
struct SharedCommands {
  explicit SharedCommands(const modules::ScreenStack& screens)
      : dialog{screens}, menu{screens}, quit{screens}, story{screens} {}

  core::Result<void> addRoutes(routing::CommandRouter& router);

  DialogAnswerController dialog;
  MenuButtonController menu;
  QuitController quit;
  StoryController story;
};

} // namespace dwe::app
