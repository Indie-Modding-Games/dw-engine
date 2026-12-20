#include <string>

#include "scripting/LuaPush.hpp"
#include "scripting/UiApiBindings.hpp"

namespace dwe::ui::scripting {
namespace {

sol::stack_object eventType(const LuaEvent& self, sol::this_state lua) {
  return result(lua,
                [&] { return *self.event != nullptr ? (*self.event)->GetType() : std::string{}; });
}

// How far a mousescroll event turned the wheel, positive down; 0 for any other event.
sol::stack_object wheel(const LuaEvent& self, sol::this_state lua) {
  return result(lua, [&] {
    return *self.event != nullptr
               ? static_cast<double>((*self.event)->GetParameter("wheel_delta_y", 0.0F))
               : 0.0;
  });
}

void stop(const LuaEvent& self) {
  if (*self.event != nullptr) {
    (*self.event)->StopPropagation();
  }
}

} // namespace

void bindEventType(sol::state& state) {
  // clang-format off
  state.new_usertype<LuaEvent>("Event", sol::no_constructor,
      "type", sol::readonly_property(&eventType),
      "wheel", sol::readonly_property(&wheel),
      "stop", &stop);
  // clang-format on
}

} // namespace dwe::ui::scripting
