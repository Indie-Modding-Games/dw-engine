#pragma once

#include <ActionMap.hpp>
#include <InputBinding.hpp>

#include <string>
#include <string_view>
#include <unordered_set>

namespace dwe::input {

// The actions that went down during a logic tick, and whether a mouse button or a key or a
// gamepad's control pressed them.
class TickPresses {
public:
  // Notes every action of map that changed is bound to.
  void note(const ActionMap& map, const Binding& changed, bool byMouse);
  void clear();

  [[nodiscard]] bool pressed(std::string_view action) const;
  [[nodiscard]] bool clicked(std::string_view action) const;
  [[nodiscard]] bool byKeyOrPad(std::string_view action) const;

private:
  std::unordered_set<std::string> pressed_;
  std::unordered_set<std::string> clicked_;
  std::unordered_set<std::string> keyOrPad_;
};

} // namespace dwe::input
