#pragma once

#include <NetSignal.hpp>
#include <RtcPeerLink.hpp>

#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "online/rooms/OnlineRooms.hpp"

namespace dwe::app {

// The public rooms as the signaling server lists them (GET /v1/rooms, read over a WebSocket: one
// snapshot per refresh), only those of this game's compatibility key. The first refresh asks the
// server what it can do (/v1/info): one without public rooms leaves the list unavailable. Rooms
// have no ping yet (no ping bars); rooms already playing are not listed.
class SignalRoomDirectory final : public RoomDirectory {
public:
  // `server`: the signaling server (wss://...); empty when none is configured. `compat`: the
  // compatibility key of the rooms this game lists (net::compatKey; all rooms when empty), asked
  // for with the first list.
  SignalRoomDirectory(std::string server, net::SocketOpener open,
                      std::function<std::string()> compat = {});

  void refresh(double nowSeconds) override;
  void tick(double nowSeconds) override;
  [[nodiscard]] DirectoryState state() const override { return state_; }
  [[nodiscard]] std::span<const RoomListing> rooms() const override { return rooms_; }
  [[nodiscard]] std::string_view error() const override { return error_; }

  // A snapshot of the list as the screens show it (also for the tests).
  [[nodiscard]] static std::vector<RoomListing> listings(std::span<const net::RoomListing> rooms);

private:
  void askList();

  std::string server_;
  net::SocketOpener open_;
  std::function<std::string()> compat_;
  // What the server said it can do: asked before a list until it answers.
  std::optional<net::ServerInfo> info_;
  std::unique_ptr<net::ServerInfoRequest> infoRequest_;
  std::unique_ptr<net::RoomListRequest> request_;
  double askedAt_ = 0.0;
  DirectoryState state_ = DirectoryState::Loading;
  std::vector<RoomListing> rooms_;
  std::string error_;
};

} // namespace dwe::app
