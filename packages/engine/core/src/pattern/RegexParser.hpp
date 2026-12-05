#pragma once

#include <CoreError.hpp>

#include <cstddef>
#include <string_view>

#include "pattern/PatternTree.hpp"

namespace dwe::core {

// Bounds that keep a hostile pattern from taking much memory or time: the program grows with every
// repetition.
constexpr std::size_t MaxPatternLength = 1024;

// Reads the subset of ECMAScript patterns that SchemaPattern documents into a tree.
Result<PatternNode> parseRegex(std::string_view source);

} // namespace dwe::core
