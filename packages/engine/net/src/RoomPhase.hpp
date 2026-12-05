#pragma once

#include <cstdint>
#include <string_view>

namespace dwe::net {

// A room's phase (apps/docs/plan/online-rooms.md, "Room states"), the same the signaling server's
// directory keeps (apps/versus-signal/src/room.ts, RoomPhase):
// - Connecting: the room is being made or joined (no code yet, or the guest is on its way).
// - Open: the host has its code and waits for a guest.
// - Connected: both are in the room and open their route.
// - Ready: both picked what they play.
// - Playing: the game (the series, the campaign) is under way.
// - Closed: it ended, someone left, it failed or it expired. Nothing leaves Closed.
enum class RoomPhase : std::uint8_t { Connecting, Open, Connected, Ready, Playing, Closed };

[[nodiscard]] std::string_view roomPhaseName(RoomPhase phase);

} // namespace dwe::net
