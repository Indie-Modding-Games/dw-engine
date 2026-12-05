#pragma once

#include <CoreError.hpp>

#include <span>

#include "schema/SchemaNode.hpp"

namespace dwe::core {

// A $ref that leads back to itself without going into the document, even through anyOf, oneOf or
// not, would never end.
Result<void> checkReferenceCycles(std::span<const SchemaNode> nodes);

} // namespace dwe::core
