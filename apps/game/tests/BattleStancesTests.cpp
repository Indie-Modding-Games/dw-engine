#include <BattleView.hpp>
#include <InputKeys.hpp>
#include <InputState.hpp>
#include <PlatformEvents.hpp>
#include <Ui.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "GamePackUi.hpp"
#include "battle/screen/BattleScreenCommands.hpp"
#include "battle/screen/BattleStances.hpp"

namespace dwe::app {
namespace {

constexpr platform::GamepadId Pad = 1;
constexpr double Distance = 5.0;

// A battle whose strip carries what the stances' controls name: a clever partner's orders in a
// Classic one, the stances themselves in a Folder one.
struct BattleUi : test::GamePackUi {
  input::InputState input{input::defaultActionMap()};

  explicit BattleUi(bool folder) : GamePackUi{"en"} {
    constexpr std::array<double, 4> Commands{1.0, 2.0, 4.0, Distance};
    load(BattleDocument, "ui/battle/document");
    ui->setSetting(BattlePhaseSetting, std::string{FightPhase});
    ui->setSetting(screens::FolderActiveSetting, folder);
    ui->setSetting("battle.menu.count", static_cast<double>(Commands.size()));
    for (std::size_t index = 0; index < Commands.size(); ++index) {
      const std::string entry = "battle.menu." + std::to_string(index) + ".";
      ui->setSetting(entry + "command", Commands.at(index));
      ui->setSetting(entry + "label", std::string{"battle.command.attack"});
      ui->setSetting(entry + "icon", "command-" + std::to_string(index + 1));
      ui->setSetting(entry + "available", true);
      ui->setSetting(entry + "current", index == 1);
    }
    input.handle(platform::GamepadConnected{
        .id = Pad, .family = platform::GamepadFamily::Xbox, .name = "pad"});
    ui->show(BattleDocument, true);
    tick();
    static_cast<void>(ui->takeCommands());
  }

  void tick() {
    const bool stances = stancesTakeDirections(*ui);
    ui->setMenuDirections({.movementKeys = !stances, .cross = !stances});
    ui->tick(input, 1.0 / 60.0);
    input.endTick();
    ui->update();
  }

  template <class Event>
  void press(Event event) {
    for (const bool down : {true, false}) {
      event.down = down;
      input.handle(event);
      tick();
    }
  }

  std::vector<double> orders() {
    std::vector<double> given;
    for (const ui::UiCommand& command : ui->takeCommands()) {
      if (const auto* number = std::get_if<double>(&command.value);
          command.name == "battle_command" && number != nullptr) {
        given.push_back(*number);
      }
    }
    return given;
  }
};

constexpr platform::GamepadButtonChanged CrossRight{
    .id = Pad, .button = platform::GamepadButton::DpadRight, .down = true};
constexpr platform::KeyChanged RightLetter{.key = input::keys::D, .down = true, .repeat = false};

} // namespace

TEST_CASE("without stances the cross and the movement keys move the battle's cursor") {
  BattleUi classic{false};
  const std::string start = classic.ui->focusedElementId(BattleDocument);
  classic.press(CrossRight);
  const std::string next = classic.ui->focusedElementId(BattleDocument);
  CHECK(next != start);
  classic.press(RightLetter);
  CHECK(classic.ui->focusedElementId(BattleDocument) != next);
  CHECK(classic.orders().empty());
}

TEST_CASE("with stances the cross and the movement keys take one and leave the cursor") {
  BattleUi folder{true};
  const std::string start = folder.ui->focusedElementId(BattleDocument);
  folder.press(CrossRight);
  CHECK(folder.orders() == std::vector{Distance});
  folder.press(RightLetter);
  CHECK(folder.orders() == std::vector{Distance});
  CHECK(folder.ui->focusedElementId(BattleDocument) == start);
}

} // namespace dwe::app
