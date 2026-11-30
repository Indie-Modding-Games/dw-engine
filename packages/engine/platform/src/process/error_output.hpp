#pragma once

#include <cstdint>

namespace dwe::platform {

// Where a started program's standard error goes: to this program's, or into its own output.
enum class ErrorOutput : std::uint8_t { Inherited, Merged };

} // namespace dwe::platform
