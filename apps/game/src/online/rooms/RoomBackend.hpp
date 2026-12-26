#pragma once

#include <RoomSession.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "online/rooms/RoomDirectory.hpp"

namespace dwe::app {

// The room's life: being opened or joined, open (waiting for players), connected, everyone ready,
// playing, or closed (left or failed; the error says why). The network's room session keeps it
// (RoomSession.hpp); the sample rooms set it themselves.
using net::RoomPhase;
using net::roomPhaseName;

struct RoomMember {
  // The player's name; empty when the room does not carry names yet (the screens name them).
  std::string name;
  std::string nameKey;
  bool host = false;
  bool ready = false;
  // The player at this machine.
  bool local = false;
  // Its profile's icon (OnlineProfile::Icons); empty when the room does not carry it.
  std::string icon;
  // Its seat is taken but its connection is still being set up (a room of more than two, #352).
  bool arriving = false;
};

// A member with no name of its own (the screens name it by its place).
[[nodiscard]] inline RoomMember unnamedMember(bool host, bool ready, bool local) {
  return {.name = {},
          .nameKey = {},
          .host = host,
          .ready = ready,
          .local = local,
          .icon = {},
          .arriving = false};
}

// The room the player is in.
struct RoomView {
  std::string code;
  std::string name;
  std::string nameKey;
  bool isHost = false;
  // Listed in the public directory (public) or reachable only by its code (private).
  bool listed = true;
  RoomPhase phase = RoomPhase::Connecting;
  int capacity = 2;
  std::vector<RoomMember> members;
  // Why the room closed or an action failed (an error code, online.error.<code>).
  std::string error;
  // The host can start now; the guest can mark itself ready now.
  bool canStart = false;
  bool canReady = false;
  bool localReady = false;
  // The mode the room was listed with, when it was joined from the list.
  std::string mode;
  // The room's game is under way (#356): a guest that readies joins it at once. Whether it takes
  // new players then (the host's choice).
  bool inProgress = false;
  bool openToNewPlayers = true;
  std::string coopDifficulty;
  std::string coopRoam{};
  // The names of the installed species in play that some player lacks or has another version of
  // (co-op); once the host's start warned of them, its next one starts anyway.
  std::string species{};
  bool startsAnyway = false;
};

// A room that could not be opened or joined, and why.
[[nodiscard]] RoomView closedRoom(std::string code, std::string error);
// A room this game just opened as its host, the host its only member.
[[nodiscard]] RoomView hostedRoom(std::string code, bool listed, int capacity);

// Opens, joins and runs the room. The co-op connection is one today (CoopScreen); the room state
// messages of the network side (#292) will carry the members, their names and the mode.
class RoomBackend {
public:
  RoomBackend() = default;
  RoomBackend(const RoomBackend&) = delete;
  RoomBackend& operator=(const RoomBackend&) = delete;
  RoomBackend(RoomBackend&&) = delete;
  RoomBackend& operator=(RoomBackend&&) = delete;
  virtual ~RoomBackend() = default;

  virtual void host(bool listed, double nowSeconds) = 0;
  virtual void join(const RoomListing& listing, double nowSeconds) = 0;
  virtual void joinByCode(std::string_view code, double nowSeconds) = 0;
  virtual void leave() = 0;
  virtual void setReady(bool ready) = 0;
  // Asks to start the room's game; false with a notice code when it cannot.
  virtual std::optional<std::string> start() = 0;
  // The host's choice: whether its game, once under way, takes new players (#356).
  virtual void setOpenToNewPlayers(bool /*open*/) {}
  virtual void setCoopRoam(std::string_view /*roam*/) {}
  virtual void tick(double nowSeconds) = 0;
  [[nodiscard]] virtual std::optional<RoomView> room() const = 0;
  // Whether a mode can be played over this backend's rooms.
  [[nodiscard]] virtual bool playable(std::string_view mode) const = 0;
};

// Sample room for development: hosting opens a room with a sample code that a sample guest joins
// and readies a moment later; joining puts the player beside a sample host. Starting says it is a
// sample instead of starting anything.
class SampleRoomBackend final : public RoomBackend {
public:
  // The sample list, to join one of its rooms by its code.
  // `connectSeconds`: how long getting into a room takes (the screens' «Connecting» step); none
  // by default.
  explicit SampleRoomBackend(const RoomDirectory& known, double connectSeconds = 0.0)
      : known_{&known}, connectSeconds_{connectSeconds} {}
  void host(bool listed, double nowSeconds) override;
  void join(const RoomListing& listing, double nowSeconds) override;
  void joinByCode(std::string_view code, double nowSeconds) override;
  void leave() override {
    room_.reset();
    pending_.reset();
  }
  void setReady(bool ready) override;
  std::optional<std::string> start() override;
  void tick(double nowSeconds) override;
  [[nodiscard]] std::optional<RoomView> room() const override { return room_; }
  [[nodiscard]] bool playable(std::string_view /*mode*/) const override { return true; }

private:
  void joinNow(const RoomListing& listing, double nowSeconds);
  // The room just asked for shows as connecting first, for connectSeconds_.
  void arrive(double nowSeconds);

  const RoomDirectory* known_;
  double connectSeconds_ = 0.0;
  std::optional<RoomView> room_;
  std::optional<RoomView> pending_;
  double openedAt_ = 0.0;
};

} // namespace dwe::app
