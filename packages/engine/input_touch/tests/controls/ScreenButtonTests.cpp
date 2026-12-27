#include <variant>

#include "TouchControlsFixtures.hpp"

using namespace dwe::input::touch;
using namespace dwe::input::touch::fixtures;
using dwe::platform::MouseButtonChanged;
using dwe::platform::MouseMoved;

namespace {

// A phone in the field with a button of the game's screen on its left half.
struct FieldWithButton {
  explicit FieldWithButton(const State& state = States[0]) : controls{laid(phone, state)} {
    changeScene(controls, [&](TouchScene& scene) { scene.screenButtons = {button}; });
  }

  void touch(FingerPhase phase, glm::vec2 point, std::uint64_t id = 7) {
    FingerEvent event = finger(phase, point, phone);
    event.id = id;
    controls.handle(event, pad);
  }

  // The mouse the game gets this frame, the platform's own among it.
  std::vector<dwe::platform::Event> pointer(std::vector<dwe::platform::Event> platformMouse = {}) {
    controls.claimPointer(platformMouse);
    return platformMouse;
  }

  const Window& phone = Windows[4];
  ScreenButton button{.low = {110.0F, 900.0F}, .high = {330.0F, 1020.0F}};
  glm::vec2 middle = (button.low + button.high) * 0.5F;
  TouchControls controls;
  std::vector<dwe::platform::Event> pad;
};

MouseMoved placeOf(const std::vector<dwe::platform::Event>& events) {
  REQUIRE(events.size() == 2);
  const auto* moved = std::get_if<MouseMoved>(events.data());
  REQUIRE(moved != nullptr);
  return *moved;
}

bool downOf(const std::vector<dwe::platform::Event>& events) {
  REQUIRE(events.size() == 2);
  const auto* change = std::get_if<MouseButtonChanged>(&events[1]);
  REQUIRE(change != nullptr);
  return change->down;
}

std::vector<dwe::platform::Event> platformClick(glm::vec2 point, bool down) {
  return {MouseMoved{.x = point.x, .y = point.y},
          MouseButtonChanged{.button = dwe::platform::MouseButton::Left, .down = down}};
}

} // namespace

TEST_CASE("a finger on a button of the screen presses it once and never moves the stick") {
  for (const State& state : {States[0], States[6]}) {
    CAPTURE(std::string{state.name});
    FieldWithButton field{state};
    field.touch(FingerPhase::Down, field.middle);
    CHECK_FALSE(field.controls.stick().active);
    CHECK(downOf(field.pointer(platformClick(field.middle, true))));
    field.touch(FingerPhase::Move, field.middle + glm::vec2{6.0F, 4.0F});
    CHECK(field.pointer(platformClick(field.middle, true)).empty());
    field.touch(FingerPhase::Up, field.middle);
    CHECK_FALSE(downOf(field.pointer(platformClick(field.middle, false))));
    CHECK(field.pointer().empty());
    CHECK(field.pad.empty());
  }
}

TEST_CASE("a tap that starts and ends in one frame presses the screen's button once") {
  FieldWithButton field;
  field.touch(FingerPhase::Down, field.middle);
  field.touch(FingerPhase::Up, field.middle);
  auto mouse = platformClick(field.middle, true);
  const auto up = platformClick(field.middle, false);
  mouse.insert(mouse.end(), up.begin(), up.end());
  const auto events = field.pointer(mouse);
  CHECK(std::ranges::count_if(events, [](const auto& event) {
          return std::holds_alternative<MouseButtonChanged>(event);
        }) == 2);
}

TEST_CASE(
    "a finger just off a button of the screen still presses it, and farther off is the stick") {
  FieldWithButton field;
  const float reach = field.controls.frame().reach();
  field.touch(FingerPhase::Down, {field.button.high.x + reach * 0.8F, field.middle.y});
  const MouseMoved place = placeOf(field.pointer());
  CHECK(place.x < field.button.high.x);
  CHECK(place.y == field.middle.y);
  CHECK_FALSE(field.controls.stick().active);
  field.touch(FingerPhase::Cancel, field.middle);
  static_cast<void>(field.pointer());
  field.touch(FingerPhase::Down, {field.button.high.x + reach * 2.0F, field.middle.y});
  CHECK(field.controls.stick().active);
  CHECK(field.pointer().empty());
}

TEST_CASE("a finger that slides off the screen's button, or is taken away, does not press it") {
  for (const FingerPhase end : {FingerPhase::Up, FingerPhase::Cancel}) {
    FieldWithButton field;
    field.touch(FingerPhase::Down, field.middle);
    static_cast<void>(field.pointer());
    const glm::vec2 away = end == FingerPhase::Up ? glm::vec2{1200.0F, 300.0F} : field.middle;
    field.touch(end, away);
    const auto events = field.pointer();
    CHECK_FALSE(downOf(events));
    CHECK(placeOf(events).x < 0.0F);
  }
}

TEST_CASE(
    "the finger on the stick keeps it over a button, and another finger can press the button") {
  FieldWithButton field;
  field.touch(FingerPhase::Down, {700.0F, 700.0F}, 1);
  REQUIRE(field.controls.stick().active);
  field.touch(FingerPhase::Move, field.middle, 1);
  CHECK(field.controls.stick().active);
  CHECK(field.pointer(platformClick(field.middle, true)).empty());
  const std::size_t moves = field.pad.size();
  CHECK(moves > 0);

  field.touch(FingerPhase::Down, field.middle, 2);
  CHECK(downOf(field.pointer()));
  field.touch(FingerPhase::Up, field.middle, 2);
  CHECK_FALSE(downOf(field.pointer()));
  CHECK(field.controls.stick().active);
  CHECK(field.pad.size() == moves);
  field.touch(FingerPhase::Up, field.middle, 1);
  CHECK(field.pointer(platformClick(field.middle, false)).empty());
}
