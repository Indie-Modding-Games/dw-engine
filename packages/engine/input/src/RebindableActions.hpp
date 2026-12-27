#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace dwe::input {

// Where an action is read. A control may drive two actions that are never read in the same place.
enum class Place : std::uint16_t {
  Field = 1U << 0U,
  // A menu's cursor and tabs.
  Menu = 1U << 1U,
  // The shops, the bags and the other lists with quantities.
  List = 1U << 2U,
  // A battle with stances and slots, and one with the original's commands.
  Battle = 1U << 3U,
  Command = 1U << 4U,
  Minigame = 1U << 5U,
  Map = 1U << 6U,
  Duel = 1U << 7U,
  Deck = 1U << 8U,
};

class Places {
public:
  constexpr Places() = default;
  constexpr Places(Place place) : bits_{static_cast<std::uint16_t>(place)} {}

  [[nodiscard]] constexpr Places operator|(Places other) const {
    Places both;
    both.bits_ = static_cast<std::uint16_t>(bits_ | other.bits_);
    return both;
  }
  [[nodiscard]] constexpr bool meets(Places other) const { return (bits_ & other.bits_) != 0; }

private:
  std::uint16_t bits_ = 0;
};

constexpr Places operator|(Place left, Place right) {
  return Places{left} | Places{right};
}

// An action of the default map and where it is read. The ones with a group are the player's to
// rebind, listed under it; the others keep their controls (the menus' arrows, the console).
struct ActionUse {
  std::string_view action;
  std::string_view group;
  Places places;
  // The movement action whose direction this one is: the two share a control without a clash.
  std::string_view direction = {};
};

// Every action that takes part in a clash, the rebindable ones in the order the controls page
// lists.
[[nodiscard]] std::span<const ActionUse> actionUses();
[[nodiscard]] const ActionUse* actionUse(std::string_view action);
[[nodiscard]] bool isRebindable(std::string_view action);

} // namespace dwe::input
