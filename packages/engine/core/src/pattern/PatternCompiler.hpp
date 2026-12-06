#pragma once

#include <optional>
#include <vector>

#include "pattern/PatternProgram.hpp"
#include "pattern/PatternTree.hpp"

namespace dwe::core {

// The program of a tree; nothing when it grows past its limit.
std::optional<std::vector<PatternInstruction>> compilePattern(const PatternNode& tree);

} // namespace dwe::core
