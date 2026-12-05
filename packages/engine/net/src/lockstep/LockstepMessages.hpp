#pragma once

#include <cstddef>
#include <cstdint>

namespace dwe::net {

// The first byte of the lockstep's messages; the other protocols on the same link use others.
inline constexpr std::uint8_t LockstepInputMessage = 0x40;
inline constexpr std::uint8_t LockstepChecksumMessage = 0x41;
// The most inputs one inputs message carries.
inline constexpr std::size_t LockstepMaxInputsPerMessage = 32;

} // namespace dwe::net
