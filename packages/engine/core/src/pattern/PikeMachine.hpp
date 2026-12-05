#pragma once

#include <span>
#include <string_view>

#include "pattern/PatternProgram.hpp"

namespace dwe::core {

// Whether the program matches anywhere in the text. Every possible match advances in step over the
// text, so the time is linear in the text and nothing recurses.
bool pikeSearch(std::span<const PatternInstruction> program, std::string_view text);

} // namespace dwe::core
