#include <dwe/input/gamepad/families.hpp>
#include <dwe/input/gamepad/family_table.hpp>

#include <algorithm>
#include <cstddef>
#include <ranges>
#include <utility>

namespace dwe::input::gamepad {

static_assert(std::ranges::all_of(std::views::iota(std::size_t{0}, FamilyTable.size()),
                                  [](std::size_t row) {
                                    return std::to_underlying(FamilyTable[row].family) == row;
                                  }),
              "FamilyTable has one row per GamepadFamily, in its order");

const FamilyInfo& familyInfo(platform::GamepadFamily family) {
  const auto row = static_cast<std::size_t>(std::to_underlying(family));
  return row < FamilyTable.size() ? FamilyTable[row] : FamilyTable.front();
}

std::optional<std::string_view> buttonSymbol(platform::GamepadFamily family,
                                             platform::GamepadButton button) {
  const auto& symbols = familyInfo(family).buttonSymbols;
  const auto found = std::ranges::find(symbols, button, &ButtonSymbol::button);
  if (found == symbols.end()) {
    return std::nullopt;
  }
  return found->symbol;
}

} // namespace dwe::input::gamepad
