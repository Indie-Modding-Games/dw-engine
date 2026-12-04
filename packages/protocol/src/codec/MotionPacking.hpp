#pragma once

#include <CoopMessages.hpp>
#include <dwe/net/wire.hpp>

#include <cstdint>
#include <optional>

namespace dwe::game::coop {

// One byte: the motion in the low two bits, the teleport count (mod TeleportWrap) above them and,
// in the top bit, whether the character's scripted clip follows.
void putMotion(net::WireWriter& out, Motion motion, const std::optional<ActionClip>& action,
               std::uint8_t teleports = 0);
// False for a motion this protocol does not know. Without teleports, the bits above the motion are
// read as part of it (a held partner has no teleport count).
[[nodiscard]] bool getMotion(net::WireReader& in, Motion& motion, std::optional<ActionClip>& action,
                             std::uint8_t* teleports = nullptr);

} // namespace dwe::game::coop
