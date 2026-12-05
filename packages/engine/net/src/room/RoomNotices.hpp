#pragma once

#include <NetSignal.hpp>
#include <PeerLink.hpp>

#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace dwe::net {

// A public room's state is re-sent this often (apps/versus-signal/src/directory.ts,
// ROOM_REFRESH_MS and STATE_MAX_AGE_MS), so a crashed host's entry leaves the list soon.
inline constexpr Millis RoomRefreshEvery{60 * 1000};

// How this player is in a room: host or guest, whether the room is in the public list, its code and
// the token of its host.
struct RoomIdentity {
  bool hosting = false;
  bool listed = false;
  std::string code;
  std::string token;
};

// The notices a public room's host sends the directory, one request at a time: each is queued, sent
// when the one before it is answered, and counted as sent or as the error it got.
class RoomNotices {
public:
  RoomNotices(std::string server, SocketOpener open)
      : server_{std::move(server)}, open_{std::move(open)} {}

  // Whether notices can be sent at all: a server is set up and sockets can be opened to it.
  [[nodiscard]] bool available() const { return !server_.empty() && open_ != nullptr; }
  void queue(std::string state) { queued_.push_back(std::move(state)); }
  // Moves the notices on (the room's identity tells the server which room it is).
  void poll(const RoomIdentity& identity);
  // A phase change restarts the refresh clock.
  void phaseChanged() { toldAt_.reset(); }
  // Whether the phase's state is due to be re-sent: `repeats` says the phase is one that is, `now`
  // the clock.
  bool refreshDue(bool repeats, Millis now);

  [[nodiscard]] bool pending() const { return request_ != nullptr || !queued_.empty(); }
  // The last notice the server refused or never answered, by its error ("bad-token", "no-room",
  // "unreachable"...); empty while they all went through.
  [[nodiscard]] const std::string& error() const { return error_; }
  // The notices the server took, in order ("connected", "ready", "playing", "closed").
  [[nodiscard]] const std::deque<std::string>& sent() const { return sent_; }
  // A server that predates the «connected» notice refused it: the lobby is not repeated to it.
  [[nodiscard]] bool connectedRefused() const { return connectedRefused_; }

private:
  std::string server_;
  SocketOpener open_;
  std::deque<std::string> queued_;
  std::unique_ptr<SignalRequest> request_;
  std::string requestState_;
  std::string error_;
  std::deque<std::string> sent_;
  std::optional<Millis> toldAt_;
  bool connectedRefused_ = false;
};

} // namespace dwe::net
