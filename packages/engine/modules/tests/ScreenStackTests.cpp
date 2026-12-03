#include <ScreenStack.hpp>
#include <dwe/input/input_state.hpp>

#include <doctest/doctest.h>

#include <string_view>

namespace dwe::modules {
namespace {

class Counted final : public FeatureScreen {
public:
  [[nodiscard]] std::string_view name() const override { return "counted"; }
  void press(const input::InputState& /*input*/) override { ++presses; }

  int presses = 0;
};

TEST_CASE("only the screen on top of the stack takes the input") {
  ScreenStack stack;
  Counted shop;
  Counted talk;
  const input::InputState input{input::ActionMap{}};
  stack.press(input);
  stack.push(shop);
  stack.push(talk);
  stack.press(input);
  CHECK(talk.presses == 1);
  CHECK(shop.presses == 0);
  stack.remove(talk);
  stack.press(input);
  CHECK(shop.presses == 1);
  CHECK(stack.top() == &shop);
}

TEST_CASE("a screen opened again moves to the top, and one closed anywhere leaves the stack") {
  ScreenStack stack;
  Counted shop;
  Counted talk;
  stack.push(shop);
  stack.push(talk);
  stack.push(shop);
  CHECK(stack.top() == &shop);
  stack.remove(talk);
  CHECK_FALSE(stack.contains(talk));
  stack.remove(shop);
  CHECK(stack.empty());
  CHECK(stack.top() == nullptr);
}

} // namespace
} // namespace dwe::modules
