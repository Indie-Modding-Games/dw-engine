#pragma once

#include <ContentPrints.hpp>
#include <CoopLink.hpp>
#include <NetSignal.hpp>
#include <RoomSession.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::app {

struct CoopConnectionDesc {
  game::coop::Identity identity;
  // This machine's installed species (session::OnlineContent::species).
  net::ContentPrints species;
  std::string configurationError;
  // Fills in the fields above and `compat`, the first time a room or a list needs them: it reads
  // every installed species' files.
  std::function<void(CoopConnectionDesc&)> identify;
  // Makes a room; a listed one goes in the signaling server's public list, with what its host
  // tells about it (none for a private room).
  std::function<std::unique_ptr<net::PeerLink>(const std::optional<net::PublicHost>& listing)> host;
  std::function<std::unique_ptr<net::PeerLink>(std::string_view)> join;
  // The host's next seat in its room of more than two seats (net::RtcPeerLink::hostSeat): the
  // room's code and token, and how many guests the host holds now. None: rooms seat two.
  std::function<std::unique_ptr<net::PeerLink>(std::string_view code, std::string_view token,
                                               int taken)>
      seat;
  // How many players a hosted room seats, host included (2 to game::coop::MaxPlayers); more than
  // two takes `seat`.
  int seats = 2;
  // The directory's compatibility key of these rooms (net::compatKey), so that only games that
  // can play together list each other's rooms.
  std::string compat;
  // The signaling server and its sockets, for a public room host's state notices
  // (net::RoomSession); none are sent without them.
  std::string signalServer;
  net::SocketOpener open;
};

// The description with its identity filled in.
inline CoopConnectionDesc& identified(CoopConnectionDesc& desc) {
  if (auto identify = std::exchange(desc.identify, {})) {
    identify(desc);
  }
  return desc;
}

// How long a guest that dropped out of a game under way keeps its seat: coming back within it, it
// gets the same player id (its seat key says it is the same player, #356).
inline constexpr net::Millis CoopRejoinGrace{5 * 60 * 1000};
// Keeps a leaving link's transport so its Leave reaches the other side before the route closes.
inline constexpr net::Millis CoopLeaveFlush{1000};

enum class CoopConnectionView { Closed, Menu, JoinEntry, Hosting, Joining, Connected, Error };

// One of the host's guests: its player id, its link and that link's generation (a new link for
// the same id is another generation).
struct CoopGuestLink {
  game::coop::PlayerId id = game::coop::GuestPlayerId;
  game::coop::CoopLink* link = nullptr;
  std::uint64_t generation = 0;
};

// On a guest: the seat key the host gave it in the last room it was in, by code. The game keeps
// it in its settings, so that it gets its seat back after a restart (a crash) as well.
struct CoopSeatTicket {
  std::string code;
  std::uint64_t key = 0;

  friend bool operator==(const CoopSeatTicket&, const CoopSeatTicket&) = default;
};

// One of the host's links: to a guest, or waiting for the next one.
struct CoopHostSeat {
  std::unique_ptr<net::PeerLink> peer;
  std::unique_ptr<game::coop::CoopLink> link;
  std::uint64_t generation = 0;
};

// A guest that dropped out of the game under way: its seat waits for it until `at` plus the
// grace.
struct CoopDeparted {
  game::coop::PlayerId id = game::coop::GuestPlayerId;
  std::uint64_t key = 0;
  net::Millis at{0};
};

// The host's side of the room: its links (its guests, and the one waiting for the next, opened
// last) and the seats it holds.
struct CoopHostSeating {
  std::vector<CoopHostSeat> seats;
  // The room still takes guests (the lobby; not once playing, nor after a seat could not open).
  bool open = false;
  // Any guest got in: from then a guest leaving no longer closes the room (a room of more seats).
  bool guestEverIn = false;
  net::SeatsNotice announced;
  bool due = false;
  bool playing = false;
  bool openToNewPlayers = true;
  std::vector<CoopDeparted> departed;
  // A waiting seat that ended without a guest is opened again from then on (not every frame while
  // the server cannot be reached).
  net::Millis retryAt{0};
  std::uint64_t keys = 0;
  // Seat keys are not a secret worth guarding (the seat only says which player comes back; its
  // save is its own), only unlikely to be guessed or repeated.
  std::mt19937_64 random{std::random_device{}()};
  std::string code;
  std::string token;
};

// A link that left, kept until its goodbye went out.
struct CoopLeavingLink {
  std::unique_ptr<net::PeerLink> peer;
  std::unique_ptr<game::coop::CoopLink> link;
  net::Millis until{0};
};

// The room this player is in or last left, the closed ones whose notices are still on their way,
// and the links saying goodbye.
struct CoopRoomNotices {
  std::optional<net::RoomSession> room;
  std::vector<net::RoomSession> closing;
  std::vector<CoopLeavingLink> leaving;
};

// This player as the rooms know it: its name and icon, and on a guest its seat in the last room.
struct CoopPlayerSide {
  std::string name = "Player";
  std::string icon;
  std::optional<CoopSeatTicket> ticket;
  // On a guest: whether the link now joining went back to its seat.
  bool returning = false;
};

// What CoopConnection keeps (CoopConnection*.cpp and CoopHostSeats.cpp work on it).
struct CoopConnectionState {
  explicit CoopConnectionState(CoopConnectionDesc given) : desc{std::move(given)} {}
  CoopConnectionState(const CoopConnectionState&) = delete;
  CoopConnectionState& operator=(const CoopConnectionState&) = delete;
  CoopConnectionState(CoopConnectionState&&) = delete;
  CoopConnectionState& operator=(CoopConnectionState&&) = delete;
  // A game that ends without closing its room still says goodbye to everyone in it.
  ~CoopConnectionState();

  CoopConnectionDesc desc;
  // The guest's link to the host.
  std::unique_ptr<net::PeerLink> peer;
  std::unique_ptr<game::coop::CoopLink> link;
  bool hosting = false;
  CoopHostSeating seating;
  CoopRoomNotices notices;
  CoopPlayerSide player;
  CoopConnectionView view = CoopConnectionView::Closed;
  std::string typed;
  std::string error;
  net::Millis now{0};
  // Changes whenever the link is replaced or dropped; the play session reads the links of the
  // generations in `inPlay`.
  std::uint64_t generation = 0;
  std::set<std::uint64_t> inPlay;
};

void closeConnection(CoopConnectionState& s);
[[nodiscard]] bool joinRoom(CoopConnectionState& s, std::string_view code);
// A new room replaces the last one; a closed one is kept until its notices reached the server.
void beginRoom(CoopConnectionState& s, net::RoomSessionDesc desc);
void closeRoom(CoopConnectionState& s, std::string reason);
void pollRoom(CoopConnectionState& s);
void settleConnection(CoopConnectionState& s, net::Millis now);
void failConnection(CoopConnectionState& s, std::string error);
[[nodiscard]] std::string_view linkFailureName(game::coop::LinkFailure failure);
[[nodiscard]] std::string_view peerFailureName(net::PeerFailure failure);
// Why a link ended: its route's failure, else the link's, else "rejected" (or nothing).
[[nodiscard]] std::string linkEndReason(const net::PeerLink* peer,
                                        const game::coop::CoopLink& link);
[[nodiscard]] std::string connectionCode(const CoopConnectionState& s);
// The guest's link to the host; on the host, its first guest's (the lowest id), else the link
// waiting for one.
[[nodiscard]] game::coop::CoopLink* connectionLink(const CoopConnectionState& s);

// The host's seats (CoopHostSeats.cpp).
[[nodiscard]] int hostSeatCount(const CoopConnectionState& s);
[[nodiscard]] std::vector<CoopGuestLink> hostGuests(const CoopConnectionState& s);
[[nodiscard]] std::vector<game::coop::PlayerId> hostArriving(const CoopConnectionState& s);
[[nodiscard]] std::vector<game::coop::PlayerId> hostHeld(const CoopConnectionState& s);
// The host's first guest's seat (the lowest id), else the one waiting for a guest.
[[nodiscard]] const CoopHostSeat* primarySeat(const CoopConnectionState& s);
// Takes one more of the host's links, a new generation; `watch`: its guest's hello goes to the seat
// admission (a room of more seats).
void addHostSeat(CoopConnectionState& s, CoopHostSeat seat, bool watch);
void markSeatsPlaying(CoopConnectionState& s);
void tickHost(CoopConnectionState& s, net::Millis now);

} // namespace dwe::app
