#include <ActionMap.hpp>
#include <InputKeys.hpp>
#include <InputState.hpp>
#include <UiInputFeed.hpp>
#include <UiNavigation.hpp>

#include <doctest/doctest.h>
#include <dwe_ui_host.h>

#include <algorithm>
#include <string_view>
#include <vector>

namespace dwe::ui {
namespace {

using platform::GamepadAxis;
using platform::GamepadButton;

constexpr double Tick = 1.0 / 60.0;
constexpr platform::GamepadId NavigationPad = 7;

class StateActions final : public ActionInput {
public:
  explicit StateActions(const input::InputState& state) : state_{&state} {}
  [[nodiscard]] bool isDown(std::string_view action) const override {
    return state_->isDown(action);
  }
  [[nodiscard]] bool wasPressed(std::string_view action) const override {
    return state_->wasPressed(action);
  }

private:
  const input::InputState* state_;
};

// Runs one logic tick: navigation reads the input, then the tick closes.
std::vector<NavCommand> tick(Navigation& navigation, input::InputState& input) {
  std::vector<NavCommand> steps;
  navigation.tick(StateActions{input}, Tick, steps);
  input.endTick();
  return steps;
}

// The same through the feed the backends read, with the controls the screen leaves to the menus.
class FeedActions final : public ActionInput {
public:
  FeedActions(const input::InputState& state, MenuDirections directions) {
    feed_.bind(state);
    feed_.setMenuDirections(directions);
  }
  [[nodiscard]] bool isDown(std::string_view action) const override { return feed_.isDown(action); }
  [[nodiscard]] bool wasPressed(std::string_view action) const override {
    return feed_.wasPressed(action);
  }

private:
  InputFeed feed_{nullptr};
};

bool navigates(const platform::Event& press, NavCommand direction, MenuDirections directions) {
  input::InputState input{input::defaultActionMap()};
  input.handle(platform::GamepadConnected{
      .id = NavigationPad, .family = platform::GamepadFamily::Xbox, .name = "pad"});
  input.handle(press);
  Navigation navigation;
  std::vector<NavCommand> steps;
  navigation.tick(FeedActions{input, directions}, Tick, steps);
  return std::ranges::count(steps, direction) == 1;
}

platform::Event keyDown(platform::KeyCode key) {
  return platform::KeyChanged{.key = key, .down = true, .repeat = false};
}

platform::Event buttonDown(GamepadButton button) {
  return platform::GamepadButtonChanged{.id = NavigationPad, .button = button, .down = true};
}

input::InputState withGamepad() {
  input::InputState input{input::defaultActionMap()};
  input.handle(platform::GamepadConnected{
      .id = NavigationPad, .family = platform::GamepadFamily::Xbox, .name = "pad"});
  return input;
}

auto keyPresser(Navigation& navigation, input::InputState& input) {
  return [&](platform::KeyCode key) {
    input.handle(platform::KeyChanged{.key = key, .down = true, .repeat = false});
    return tick(navigation, input);
  };
}

} // namespace

TEST_CASE("keys, the stick and the pad's D-pad step: the arrows navigate, the D-pad picks a "
          "stance") {
  Navigation navigation;
  input::InputState input = withGamepad();

  input.handle(platform::KeyChanged{.key = input::keys::Down, .down = true, .repeat = false});
  CHECK(tick(navigation, input) == std::vector{NavCommand::Down});
  input.handle(platform::KeyChanged{.key = input::keys::Down, .down = false, .repeat = false});
  CHECK(tick(navigation, input).empty());

  // The pad's D-pad picks the battle's quick stances (apps/docs/architecture/controls.md).
  input.handle(platform::GamepadButtonChanged{
      .id = NavigationPad, .button = GamepadButton::DpadUp, .down = true});
  CHECK(tick(navigation, input) == std::vector{NavCommand::BattleStanceAggressive});
  input.handle(platform::GamepadButtonChanged{
      .id = NavigationPad, .button = GamepadButton::DpadUp, .down = false});
  CHECK(tick(navigation, input).empty());

  // A stick only counts once it is pushed past the threshold.
  input.handle(
      platform::GamepadAxisMoved{.id = NavigationPad, .axis = GamepadAxis::LeftX, .value = 0.3F});
  CHECK(tick(navigation, input).empty());
  input.handle(
      platform::GamepadAxisMoved{.id = NavigationPad, .axis = GamepadAxis::LeftX, .value = 0.9F});
  CHECK(tick(navigation, input) == std::vector{NavCommand::Right});
  input.handle(
      platform::GamepadAxisMoved{.id = NavigationPad, .axis = GamepadAxis::LeftX, .value = 0.0F});
  CHECK(tick(navigation, input).empty());
}

TEST_CASE("the movement keys and the pad's D-pad navigate wherever the arrows do") {
  struct Direction {
    NavCommand command;
    platform::KeyCode letter;
    platform::KeyCode arrow;
    GamepadButton cross;
  };
  for (const Direction& direction : {
           Direction{NavCommand::Up, input::keys::W, input::keys::Up, GamepadButton::DpadUp},
           Direction{NavCommand::Left, input::keys::A, input::keys::Left, GamepadButton::DpadLeft},
           Direction{NavCommand::Down, input::keys::S, input::keys::Down, GamepadButton::DpadDown},
           Direction{NavCommand::Right, input::keys::D, input::keys::Right,
                     GamepadButton::DpadRight},
       }) {
    const std::string_view name = actionOf(direction.command);
    CAPTURE(name);
    CHECK(navigates(keyDown(direction.letter), direction.command, {}));
    CHECK(navigates(keyDown(direction.arrow), direction.command, {}));
    CHECK(navigates(buttonDown(direction.cross), direction.command, {}));

    // A battle's stances take both; a text field only the letters.
    const MenuDirections battle{.movementKeys = false, .cross = false};
    CHECK_FALSE(navigates(keyDown(direction.letter), direction.command, battle));
    CHECK_FALSE(navigates(buttonDown(direction.cross), direction.command, battle));
    CHECK(navigates(keyDown(direction.arrow), direction.command, battle));
    const MenuDirections writing{.movementKeys = false};
    CHECK_FALSE(navigates(keyDown(direction.letter), direction.command, writing));
    CHECK(navigates(buttonDown(direction.cross), direction.command, writing));
  }
}

TEST_CASE("the menus follow the player's own movement keys") {
  input::ActionMap map = input::defaultActionMap();
  map.clear("move_up");
  map.bind("move_up", input::KeyBinding{input::keys::L});
  input::InputState input{map};
  input.handle(keyDown(input::keys::L));
  CHECK(FeedActions{input, {}}.wasPressed("nav_up"));
  input::InputState letter{map};
  letter.handle(keyDown(input::keys::W));
  CHECK_FALSE(FeedActions{letter, {}}.wasPressed("nav_up"));
}

static_assert(static_cast<int>(NavCommand::BattleTarget) == DWE_UI_NAV_BATTLE_TARGET);
static_assert(static_cast<int>(NavCommand::CardMenu) == DWE_UI_NAV_CARD_MENU);
static_assert(static_cast<int>(NavCommand::MapBack) == DWE_UI_NAV_MAP_BACK);
static_assert(static_cast<int>(NavCommand::BattleSlot4) == DWE_UI_NAV_BATTLE_SLOT4);

TEST_CASE("a battle's four technique slots have their number keys") {
  Navigation navigation;
  input::InputState input{input::defaultActionMap()};
  const auto press = keyPresser(navigation, input);
  CHECK(press(input::keys::Digit1) == std::vector{NavCommand::BattleSlot1});
  CHECK(press(input::keys::Digit4) == std::vector{NavCommand::BattleSlot4});
}

TEST_CASE("the card duel's keys and pad buttons") {
  Navigation navigation;
  input::InputState input = withGamepad();
  const auto press = keyPresser(navigation, input);
  CHECK(std::ranges::contains(press(input::keys::D), NavCommand::CardCharge));
  CHECK(std::ranges::contains(press(input::keys::C), NavCommand::CardRedraw));
  CHECK(std::ranges::contains(press(input::keys::V), NavCommand::CardLook));
  CHECK(std::ranges::contains(press(input::keys::Escape), NavCommand::CardMenu));
  input.handle(platform::GamepadButtonChanged{
      .id = NavigationPad, .button = GamepadButton::West, .down = true});
  CHECK(std::ranges::contains(tick(navigation, input), NavCommand::CardLook));
}

TEST_CASE("the world map's keys and pad buttons") {
  Navigation navigation;
  input::InputState input = withGamepad();
  const auto press = keyPresser(navigation, input);
  CHECK(std::ranges::contains(press(input::keys::Equals), NavCommand::MapZoomIn));
  CHECK(std::ranges::contains(press(input::keys::PageDown), NavCommand::MapZoomOut));
  CHECK(std::ranges::contains(press(input::keys::H), NavCommand::MapHome));
  CHECK(std::ranges::contains(press(input::keys::G), NavCommand::MapGoal));
  CHECK(std::ranges::contains(press(input::keys::B), NavCommand::MapSearch));
  CHECK(std::ranges::contains(press(input::keys::L), NavCommand::MapLegend));
  CHECK(std::ranges::contains(press(input::keys::Escape), NavCommand::MapBack));
  CHECK(press(input::keys::SystemBack) == std::vector{NavCommand::MapBack});
  input.handle(platform::GamepadAxisMoved{
      .id = NavigationPad, .axis = GamepadAxis::RightTrigger, .value = 1.0F});
  CHECK(std::ranges::contains(tick(navigation, input), NavCommand::MapZoomIn));
}

TEST_CASE("confirm, cancel and menu come from every device") {
  Navigation navigation;
  input::InputState input = withGamepad();

  input.handle(platform::KeyChanged{.key = input::keys::Return, .down = true, .repeat = false});
  CHECK(tick(navigation, input) == std::vector{NavCommand::Confirm});
  input.handle(platform::KeyChanged{.key = input::keys::Return, .down = false, .repeat = false});
  input.handle(platform::KeyChanged{.key = input::keys::LeftCtrl, .down = true, .repeat = false});
  CHECK(tick(navigation, input) == std::vector{NavCommand::Cancel});
  input.handle(platform::KeyChanged{.key = input::keys::Tab, .down = true, .repeat = false});
  CHECK(tick(navigation, input) ==
        std::vector{NavCommand::Menu, NavCommand::MapFriend, NavCommand::DeckSide});

  input.handle(platform::GamepadButtonChanged{
      .id = NavigationPad, .button = GamepadButton::South, .down = true});
  CHECK(tick(navigation, input) == std::vector{NavCommand::Confirm});
  input.handle(platform::GamepadButtonChanged{
      .id = NavigationPad, .button = GamepadButton::East, .down = true});
  CHECK(tick(navigation, input) == std::vector{NavCommand::Cancel});
  input.handle(platform::GamepadButtonChanged{
      .id = NavigationPad, .button = GamepadButton::North, .down = true});
  CHECK(tick(navigation, input) ==
        std::vector{NavCommand::Menu, NavCommand::MapGoal, NavCommand::DeckSide});
  // Held buttons do not repeat.
  CHECK(tick(navigation, input).empty());
}

TEST_CASE("Q and E, and the pad's shoulders, step a page's tabs once per press") {
  Navigation navigation;
  input::InputState input = withGamepad();

  input.handle(platform::KeyChanged{.key = input::keys::Q, .down = true, .repeat = false});
  CHECK(tick(navigation, input) == std::vector{NavCommand::TabPrevious});
  CHECK(tick(navigation, input).empty());
  input.handle(platform::KeyChanged{.key = input::keys::Q, .down = false, .repeat = false});
  input.handle(platform::KeyChanged{.key = input::keys::E, .down = true, .repeat = false});
  CHECK(tick(navigation, input) == std::vector{NavCommand::TabNext});
  input.handle(platform::KeyChanged{.key = input::keys::E, .down = false, .repeat = false});

  input.handle(platform::GamepadButtonChanged{
      .id = NavigationPad, .button = GamepadButton::LeftShoulder, .down = true});
  // The pad's shoulders are the card duel's charge and new hand too, and the right one the battle's
  // next foe: a page with tabs ignores those steps, as they ignore the tab's
  // (apps/docs/architecture/controls.md).
  CHECK(tick(navigation, input) == std::vector{NavCommand::TabPrevious, NavCommand::CardCharge});
  input.handle(platform::GamepadButtonChanged{
      .id = NavigationPad, .button = GamepadButton::RightShoulder, .down = true});
  CHECK(tick(navigation, input) == std::vector{NavCommand::TabNext, NavCommand::BattleTarget,
                                               NavCommand::CardRedraw, NavCommand::MapFriend});
  CHECK(actionOf(NavCommand::TabPrevious) == "tab_previous");
  CHECK(actionOf(NavCommand::TabNext) == "tab_next");
}

TEST_CASE("a held direction repeats after a delay, then at a steady rate") {
  Navigation navigation{NavigationTiming{.firstRepeatSeconds = 0.24, .repeatSeconds = 0.1}};
  input::InputState input{input::defaultActionMap()};
  input.handle(platform::KeyChanged{.key = input::keys::Down, .down = true, .repeat = false});

  int steps = 0;
  std::vector<int> stepTicks;
  for (int index = 0; index < 60; ++index) {
    if (!tick(navigation, input).empty()) {
      ++steps;
      stepTicks.push_back(index);
    }
  }
  // One step at once, the first repeat after 0.24 s (tick 15), then one every 0.1 s (6 ticks): 9
  // steps in a second.
  REQUIRE(stepTicks.size() >= 3);
  CHECK(stepTicks[0] == 0);
  CHECK(stepTicks[1] == 15);
  CHECK(stepTicks[2] - stepTicks[1] == 6);
  CHECK(steps == 9);
}

TEST_CASE("a tap shorter than a tick still steps") {
  Navigation navigation;
  input::InputState input{input::defaultActionMap()};
  input.handle(platform::KeyChanged{.key = input::keys::Up, .down = true, .repeat = false});
  input.handle(platform::KeyChanged{.key = input::keys::Up, .down = false, .repeat = false});
  CHECK(tick(navigation, input) == std::vector{NavCommand::Up});
}

TEST_CASE("after a reset a direction held from before does nothing until released") {
  Navigation navigation;
  input::InputState input{input::defaultActionMap()};
  input.handle(platform::KeyChanged{.key = input::keys::Up, .down = true, .repeat = false});
  CHECK(tick(navigation, input) == std::vector{NavCommand::Up});
  navigation.reset();
  for (int index = 0; index < 60; ++index) {
    CHECK(tick(navigation, input).empty());
  }
  input.handle(platform::KeyChanged{.key = input::keys::Up, .down = false, .repeat = false});
  CHECK(tick(navigation, input).empty());
  input.handle(platform::KeyChanged{.key = input::keys::Up, .down = true, .repeat = false});
  CHECK(tick(navigation, input) == std::vector{NavCommand::Up});
}

} // namespace dwe::ui
