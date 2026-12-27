#pragma once

#include <TouchScene.hpp>
#include <Ui.hpp>

#include <vector>

namespace dwe::app::touch {

// What the player can press on the HUD and in a fight as it is drawn now: the menu's and the care
// badge's buttons, the minimap (MinimapTap), the shop job's rules and the fight's commands.
[[nodiscard]] std::vector<input::touch::ScreenButton> hudTapTargets(const ui::Ui& ui);

} // namespace dwe::app::touch
