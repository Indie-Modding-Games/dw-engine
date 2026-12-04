#pragma once

#include <cstdint>

namespace dwe::content {

// Why a picked image could not be staged: CueNeedsBin asks the player to pick the sheet's .bin.
enum class PickedImageProblem : std::uint8_t { CannotStage, CueNeedsBin };

} // namespace dwe::content
