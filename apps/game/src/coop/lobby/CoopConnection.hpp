#pragma once

#include <dwe/game/coop/link.hpp>
#include <dwe/net/room_session.hpp>
#include <dwe/net/signal.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "coop/lobby/CoopConnectionFacets.hpp"
#include "coop/lobby/CoopConnectionState.hpp"

namespace dwe::app {

// App-level host/join handshake. It owns the transports and CoopLinks for as long as the room is
// open, and keeps the room code and failure state available to the UI. The room's phase is a
// net::RoomSession: it follows the link, the lobby says when everyone is ready and when play
// starts, and a public room's host tells the directory.
//
// A guest has one link, to the host. The host has one link per guest (#352): in a room of more
// than two seats it keeps one more link waiting for the next guest while the room is in its lobby,
// gives each guest the lowest free player id, and a guest that leaves frees its seat without
// closing the room for the others.
//
// A room of more seats goes on taking players once its game started (#356): the host keeps a link
// waiting while it plays, a late joiner comes in through it as in the lobby, and a guest that
// dropped comes back to its own seat and player id within CoopRejoinGrace. The host may close the
// game to new players (openToNewPlayers); a returning guest still gets in.
//
// entry() is the typed code, seating() who is in, handover() which links play reads, phase() how
// far the room got and player() this player as the rooms know it.
class CoopConnection {
public:
  using View = CoopConnectionView;
  using Guest = CoopGuestLink;
  using SeatTicket = CoopSeatTicket;

  explicit CoopConnection(CoopConnectionDesc desc) : state_{std::move(desc)} {}
  void open();
  void close() { closeConnection(state_); }
  [[nodiscard]] bool host(bool listed = false);
  // Joins a room by its code at once, without the typed entry (a room picked from the list, or a
  // code typed on the rooms screen).
  bool join(std::string_view code) { return joinRoom(state_, code); }
  void tick(net::Millis now);

  [[nodiscard]] View view() const { return state_.view; }
  [[nodiscard]] bool connected() const { return state_.view == View::Connected; }
  [[nodiscard]] std::string code() const { return connectionCode(state_); }
  [[nodiscard]] std::string_view error() const { return state_.error; }
  // The guest's link to the host; on the host, its first guest's (the lowest id), else the link
  // waiting for one.
  [[nodiscard]] game::coop::CoopLink* link() { return connectionLink(state_); }
  [[nodiscard]] const game::coop::CoopLink* link() const { return connectionLink(state_); }
  // The room this player is in or last left (nullptr before the first one).
  [[nodiscard]] const net::RoomSession* room() const {
    return state_.notices.room ? &*state_.notices.room : nullptr;
  }
  [[nodiscard]] bool isHost() const { return state_.hosting; }
  [[nodiscard]] CoopCodeEntry entry() { return CoopCodeEntry{state_}; }
  [[nodiscard]] CoopSeating seating() const { return CoopSeating{state_}; }
  [[nodiscard]] CoopLinkHandover handover() { return CoopLinkHandover{state_}; }
  [[nodiscard]] CoopRoomPhase phase() { return CoopRoomPhase{state_}; }
  [[nodiscard]] CoopPlayerCard player() { return CoopPlayerCard{state_}; }

private:
  CoopConnectionState state_;
};

[[nodiscard]] std::string_view coopConnectionViewName(CoopConnection::View view);
// A seat ticket as the settings keep it ("<code>:<key in hex>"), and back (none when malformed).
[[nodiscard]] std::string seatTicketText(const CoopConnection::SeatTicket& ticket);
[[nodiscard]] std::optional<CoopConnection::SeatTicket> parseSeatTicket(std::string_view text);

} // namespace dwe::app
