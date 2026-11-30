#include <dwe/input/keyboard_mouse/keyboard_mouse.hpp>

#include <doctest/doctest.h>

using namespace dwe::input::keyboard_mouse;
using namespace dwe::platform;

namespace {

constexpr KeyCode KeyA = 4;

} // namespace

TEST_CASE("the pointer's place is kept, and only a real move counts as moved for the tick") {
  KeyboardMouse device;
  CHECK_FALSE(device.pointer().has_value());
  CHECK_FALSE(device.movePointer(MouseMoved{.x = 100.0F, .y = 50.0F}));
  REQUIRE(device.pointer().has_value());
  CHECK(device.pointer()->x == 100.0F);
  CHECK_FALSE(device.pointerMoved()); // the first report is where it was
  device.endTick();
  CHECK(device.movePointer(MouseMoved{.x = 140.0F, .y = 50.0F}));
  CHECK(device.pointerMoved());
  device.endTick();
  CHECK_FALSE(device.pointerMoved());
  // A move the UI kept for itself still places the pointer, without counting as the player's.
  device.notePointer(MouseMoved{.x = 300.0F, .y = 200.0F});
  CHECK(device.pointer()->x == 300.0F);
  CHECK(device.pointer()->y == 200.0F);
  CHECK_FALSE(device.pointerMoved());
}

TEST_CASE("keys and mouse buttons hold until released, or until the focus is lost") {
  KeyboardMouse device;
  device.setKey(KeyA, true);
  device.setMouseButton(MouseButton::Left, true);
  CHECK(device.value(KeyBinding{KeyA}) == 1.0F);
  CHECK(device.value(MouseBinding{MouseButton::Left}) == 1.0F);
  device.setKey(KeyA, false);
  CHECK(device.value(KeyBinding{KeyA}) == 0.0F);
  device.releaseAll();
  CHECK(device.value(MouseBinding{MouseButton::Left}) == 0.0F);
}
