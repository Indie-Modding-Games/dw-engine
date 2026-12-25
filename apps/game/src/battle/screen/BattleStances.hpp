#pragma once

#include <Ui.hpp>

namespace dwe::app {

// Whether the battle on screen has stances, which take the movement keys and the pad's cross for
// themselves. A Classic battle has none, and the bag over a battle is a menu like any other.
[[nodiscard]] bool stancesTakeDirections(const ui::Ui& ui);

} // namespace dwe::app
