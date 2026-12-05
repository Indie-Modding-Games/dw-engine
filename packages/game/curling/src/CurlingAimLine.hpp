#pragma once

#include <CurlingTurn.hpp>
#include <CurlingTypes.hpp>

#include <cstdint>
#include <optional>

namespace dwe::game::curling {

// KAR_renderAimArrow: the dotted line ahead of the stone in a hand while its thrower aims (states 6
// and 7).
class AimLine {
public:
  // The line for this frame: its shade's wave runs on the turn's counter (MAIN_D_80135252).
  void update(TurnState& turn, std::int32_t facing, Point from);
  [[nodiscard]] const std::optional<AimArrow>& arrow() const { return arrow_; }

private:
  std::int32_t gap_ = 0; // MAIN_D_80135238: the dot left out, three frames each
  std::optional<AimArrow> arrow_;
};

} // namespace dwe::game::curling
