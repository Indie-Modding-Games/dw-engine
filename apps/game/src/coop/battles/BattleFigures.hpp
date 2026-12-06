#pragma once

#include <CoopProtocol.hpp>
#include <FieldFeature.hpp>
#include <FieldFighters.hpp>
#include <FighterFigure.hpp>

namespace dwe::app {

// A fighter's figure on the field as the battle's frames carry it, and back as the guest's field
// holds it.
[[nodiscard]] game::coop::BattleFigure figureOf(const HeldFigure& held);
[[nodiscard]] FighterFigure fighterOf(const game::coop::BattleFigure& figure);

} // namespace dwe::app
