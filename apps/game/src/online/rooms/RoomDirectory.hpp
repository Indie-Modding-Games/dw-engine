#pragma once

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::app {

// The online rooms behind the «Search rooms» and «Room» screens (ui/online_rooms, ui/online_room),
// published to the UI API's online namespace (ui/api/online.lua). The screens only see what this
// publishes; where each piece comes from is behind two seams, so the network side (the public room
// directory and the room state messages, #291/#292) plugs in without touching the screens:
// - RoomDirectory lists the open public rooms.
// - RoomBackend opens, joins and runs the room the player is in.
// The development source (SampleDirectory, SampleRoomBackend) fills both with sample data, marked
// as such on screen, to look at the screens without a second machine.

// Most players a room holds: its host and up to three guests
// (apps/docs/architecture/coop-browser-4p.md in #339). The co-op link plays one guest today, so its
// rooms say capacity 2 until the protocol, runtime and simulation take four.
inline constexpr int MaxRoomPlayers = 4;

// A public room's state in the directory: waiting for players, full (shown, but disabled), or
// starting its game.
// A room in the list: waiting for players, full, starting, or with its game under way and seats
// for more (#356: it is joined as a waiting one is).
enum class ListingState { Waiting, Full, Starting, InProgress };

[[nodiscard]] std::string_view listingStateName(ListingState state);

// A room of the public list, with the fields of the directory's RoomListing (#339:
// apps/versus-signal/src/room.ts) plus the two the screens show that it does not carry yet.
struct RoomListing {
  std::string roomId;
  std::string joinCode;
  // The name and message the host gave it (plain text, bounded by the directory); a sample room
  // carries a text key for its name instead (nameKey).
  std::string name;
  std::string message;
  std::string hostName;
  int players = 1;
  int capacity = MaxRoomPlayers;
  // When it opened, in milliseconds since the epoch.
  double createdAt = 0.0;
  ListingState state = ListingState::Waiting;
  // Not in the directory yet: the sample's text key for its name, the game mode (campaign, versus,
  // training or free; RoomModes; the directory lists co-op rooms only, so campaign) and the round
  // trip in milliseconds (negative when nobody measured it).
  std::string nameKey;
  std::string mode = "campaign";
  int pingMs = -1;
};

// Whether a listed room takes one more player: waiting and not full.
[[nodiscard]] inline bool hasSeat(const RoomListing& room) {
  return (room.state == ListingState::Waiting || room.state == ListingState::InProgress) &&
         room.players < room.capacity;
}

// What the list is doing: asking, ready with its rooms, or unavailable (with an error code).
enum class DirectoryState { Loading, Ready, Unavailable };

class RoomDirectory {
public:
  RoomDirectory() = default;
  RoomDirectory(const RoomDirectory&) = delete;
  RoomDirectory& operator=(const RoomDirectory&) = delete;
  RoomDirectory(RoomDirectory&&) = delete;
  RoomDirectory& operator=(RoomDirectory&&) = delete;
  virtual ~RoomDirectory() = default;

  // Asks for the list again.
  virtual void refresh(double nowSeconds) = 0;
  virtual void tick(double nowSeconds) = 0;
  [[nodiscard]] virtual DirectoryState state() const = 0;
  [[nodiscard]] virtual std::span<const RoomListing> rooms() const = 0;
  [[nodiscard]] virtual std::string_view error() const = 0;
};

// A directory that lists nothing: rooms are joined by code only (the tests; the game reads the
// signaling server's list, online_signal_directory.hpp).
class UnlistedDirectory final : public RoomDirectory {
public:
  void refresh(double /*nowSeconds*/) override {}
  void tick(double /*nowSeconds*/) override {}
  [[nodiscard]] DirectoryState state() const override { return DirectoryState::Unavailable; }
  [[nodiscard]] std::span<const RoomListing> rooms() const override { return {}; }
  [[nodiscard]] std::string_view error() const override { return "directory_unavailable"; }
};

// Sample rooms for development: a short wait as if asking a server, then a fixed list (some full,
// some versus, more than a page). Their names are text keys, never species or brand names.
class SampleDirectory final : public RoomDirectory {
public:
  explicit SampleDirectory(bool empty = false) : empty_{empty} {}
  void refresh(double nowSeconds) override;
  void tick(double nowSeconds) override;
  [[nodiscard]] DirectoryState state() const override { return state_; }
  [[nodiscard]] std::span<const RoomListing> rooms() const override { return rooms_; }
  [[nodiscard]] std::string_view error() const override { return {}; }

private:
  bool empty_ = false;
  DirectoryState state_ = DirectoryState::Loading;
  std::optional<double> askedAt_;
  std::vector<RoomListing> rooms_;
};

} // namespace dwe::app
