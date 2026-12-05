#pragma once

#include <NetSignal.hpp>
#include <PeerLink.hpp>
#include <RoomPhase.hpp>

#include <cstdint>
#include <deque>
#include <string>
#include <string_view>

#include "room/RoomNotices.hpp"
#include "room/RoomPhases.hpp"

namespace dwe::net {

struct RoomSessionDesc {
  bool hosting = false;
  // The room is in the public list. A private room sends no notices, though a room of more than two
  // seats gets a token for its next seats.
  bool listed = false;
  // The code the guest joins with (the host gets its own from the server).
  std::string code;
  // The signaling server and how to open sockets to it, for a public room host's notices (empty:
  // none are sent).
  std::string server;
  SocketOpener open;
};

// The room a player is in, as an explicit phase instead of what a screen or a link implies. The
// flows (VersusFlow, the co-op connection) follow their link with observe() and say what they
// know only themselves (ready, playing, closed). A public room's host tells the directory each of
// those (`POST /v1/rooms/<code>/state` with the room's token, sent over a WebSocket one at a time);
// a notice that fails is logged and the room goes on: the directory's entry then expires by
// itself. Nothing blocks: poll() moves the notices on, also once the room is closed, so keep the
// session until noticesPending() is false to let «closed» reach the server.
class RoomSession {
public:
  explicit RoomSession(RoomSessionDesc desc);

  // Follows the room's link: its code (Open), the other peer (Connected), its failure (Closed).
  void observe(const PeerLink& link);
  // Both players picked what they play (Connected -> Ready), or one took it back (Ready ->
  // Connected).
  void markReady(bool ready);
  // The game started (from Connected or Ready).
  void markPlaying();
  // The room ended: left, finished or failed (`reason`, an error code, empty when it just ended).
  void close(std::string reason = {});
  // Moves the host's notices on.
  void poll();
  // poll(), and once the guests are in, re-sends the room's state every RoomRefreshEvery.
  void poll(Millis now);

  [[nodiscard]] RoomPhase phase() const { return phases_.phase(); }
  [[nodiscard]] bool hosting() const { return identity_.hosting; }
  [[nodiscard]] const std::string& code() const { return identity_.code; }
  // A public room: its host has a token for the directory.
  [[nodiscard]] bool listed() const { return identity_.listed && !identity_.token.empty(); }
  // Why it closed (the link's failure, if that was it), and the reason given to close().
  [[nodiscard]] PeerFailure failure() const { return phases_.failure(); }
  [[nodiscard]] const std::string& closeReason() const { return phases_.reason(); }
  [[nodiscard]] bool noticesPending() const { return notices_.pending(); }
  // The directory notices of a public room's host: the last error, and those the server took.
  [[nodiscard]] const RoomNotices& notices() const { return notices_; }

private:
  // Moves to `next` if the room's phases allow it, and tells the directory what that calls for.
  void enter(RoomPhase next);
  void notify(std::string state);

  RoomIdentity identity_;
  RoomPhases phases_;
  RoomNotices notices_;
};

} // namespace dwe::net
