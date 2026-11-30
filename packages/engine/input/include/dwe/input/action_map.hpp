#pragma once

#include <dwe/input/binding.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace dwe::input {

// Which physical controls drive each action. The game only ever asks about actions ("confirm",
// "move_left"), never about keys or buttons, so every action works with every device and can be
// rebound.
class ActionMap {
public:
  void bind(std::string_view action, Binding binding);

  // Removes every binding of an action.
  void clear(std::string_view action);

  // The bindings of an action; empty if the action has none.
  [[nodiscard]] const std::vector<Binding>& bindings(std::string_view action) const;

  struct Entry {
    std::string action;
    std::vector<Binding> bindings;
  };

  [[nodiscard]] const std::vector<Entry>& entries() const { return entries_; }

private:
  std::vector<Entry> entries_;
};

// The bindings a new player starts with: keyboard and mouse, and the same layout on every gamepad.
ActionMap defaultActionMap();

} // namespace dwe::input
