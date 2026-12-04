// The sample rooms and list (development): fixed rooms with text-key names, a sample guest that
// joins a hosted room and readies, and the shared parts of the list and room types.
#include <dwe/net/room_session.hpp>

#include <algorithm>
#include <cctype>
#include <format>
#include <string>
#include <utility>
#include <vector>

#include "online/rooms/OnlineProfile.hpp"
#include "online/rooms/RoomBackend.hpp"
#include "online/rooms/RoomDirectory.hpp"

namespace dwe::app {
namespace {

// How long the sample list takes to answer, as if asking a server.
constexpr double SampleAnswerSeconds = 0.6;
// A sample guest joins a hosted sample room every this long, and is ready as long after joining.
constexpr double SampleGuestSeconds = 2.0;
// How many sample guests join a hosted sample room: one seat stays free, to show a waiting one.
constexpr int SampleGuests = MaxRoomPlayers - 2;
constexpr std::string_view SampleCode = "K7Q2";
constexpr std::string_view SampleCoopDifficulty = "standard";

RoomListing sampleRoom(std::string_view code, int number, std::string_view mode, int players,
                       int pingMs) {
  return {.roomId = std::string{code},
          .joinCode = std::string{code},
          .name = {},
          .message = {},
          .hostName = {},
          .players = players,
          .capacity = MaxRoomPlayers,
          .createdAt = 0.0,
          .state = players < MaxRoomPlayers ? ListingState::Waiting : ListingState::Full,
          .nameKey = std::format("online.sample.room_{}", number),
          .mode = std::string{mode},
          .pingMs = pingMs};
}

std::vector<RoomListing> sampleRooms() {
  return {
      sampleRoom("H3MP", 1, "campaign", 1, 38),  sampleRoom("T9RX", 2, "campaign", 3, 72),
      sampleRoom("B4NK", 3, "versus", 4, 64),    sampleRoom("W2CJ", 4, "campaign", 2, 140),
      sampleRoom("Z8LD", 5, "versus", 1, 210),   sampleRoom("P5QF", 6, "campaign", 4, 95),
      sampleRoom("Y6VS", 7, "campaign", 1, 320),
  };
}

RoomMember sampleMember(int number, bool host, bool ready) {
  return {.name = {},
          .nameKey = std::format("online.sample.player_{}", number),
          .host = host,
          .ready = ready,
          .local = false,
          .icon = std::string{OnlineProfile::Icons.at(static_cast<std::size_t>(number) %
                                                      OnlineProfile::Icons.size())},
          .arriving = false};
}

std::string upper(std::string_view text) {
  std::string out{text};
  std::ranges::transform(out, out.begin(), [](unsigned char letter) {
    return static_cast<char>(std::toupper(letter));
  });
  return out;
}

} // namespace

std::string_view listingStateName(ListingState state) {
  switch (state) {
  case ListingState::Waiting:
    return "waiting";
  case ListingState::Full:
    return "full";
  case ListingState::Starting:
    return "starting";
  case ListingState::InProgress:
    return "in_progress";
  }
  return "full";
}

RoomView closedRoom(std::string code, std::string error) {
  return {.code = std::move(code),
          .name = {},
          .nameKey = {},
          .isHost = false,
          .listed = false,
          .phase = RoomPhase::Closed,
          .capacity = 2,
          .members = {},
          .error = std::move(error),
          .canStart = false,
          .canReady = false,
          .localReady = false,
          .mode = {},
          .inProgress = false,
          .openToNewPlayers = true,
          .coopDifficulty = {}};
}

RoomView hostedRoom(std::string code, bool listed, int capacity) {
  return {.code = std::move(code),
          .name = {},
          .nameKey = {},
          .isHost = true,
          .listed = listed,
          .phase = RoomPhase::Open,
          .capacity = capacity,
          .members = {unnamedMember(true, false, true)},
          .error = {},
          .canStart = false,
          .canReady = false,
          .localReady = false,
          .mode = {},
          .inProgress = false,
          .openToNewPlayers = true,
          .coopDifficulty = {}};
}

DirectoryState SampleDirectory::state() const {
  return state_;
}

std::span<const RoomListing> SampleDirectory::rooms() const {
  return rooms_;
}

std::string_view SampleDirectory::error() const {
  return {};
}

void SampleDirectory::refresh(double nowSeconds) {
  askedAt_ = nowSeconds;
  state_ = DirectoryState::Loading;
}

void SampleDirectory::tick(double nowSeconds) {
  if (!askedAt_) {
    refresh(nowSeconds);
  }
  if (state_ == DirectoryState::Loading && nowSeconds - *askedAt_ >= SampleAnswerSeconds) {
    rooms_ = empty_ ? std::vector<RoomListing>{} : sampleRooms();
    state_ = DirectoryState::Ready;
  }
}

void SampleRoomBackend::host(bool listed, double nowSeconds) {
  room_ = hostedRoom(std::string{SampleCode}, listed, MaxRoomPlayers);
  room_->nameKey = "online.sample.my_room";
  room_->coopDifficulty = std::string{SampleCoopDifficulty};
  openedAt_ = nowSeconds;
  arrive(nowSeconds);
}

void SampleRoomBackend::arrive(double nowSeconds) {
  pending_.reset();
  if (connectSeconds_ <= 0.0 || !room_) {
    return;
  }
  pending_ = room_;
  RoomView& connecting = *room_;
  connecting.phase = RoomPhase::Connecting;
  connecting.error.clear();
  connecting.members.clear();
  connecting.canStart = false;
  connecting.canReady = false;
  if (connecting.isHost) {
    // The server has not made the room yet: no code to share.
    connecting.code.clear();
  }
  openedAt_ = nowSeconds;
}

void SampleRoomBackend::join(const RoomListing& listing, double nowSeconds) {
  joinNow(listing, nowSeconds);
  arrive(nowSeconds);
}

void SampleRoomBackend::joinNow(const RoomListing& listing, double nowSeconds) {
  if (!hasSeat(listing)) {
    room_ = closedRoom(listing.joinCode, "room_full");
    return;
  }
  // Its host, the guests already in it (the first of them ready) and this player.
  std::vector<RoomMember> members{sampleMember(1, true, false)};
  for (int guest = 2; guest <= listing.players; ++guest) {
    members.push_back(sampleMember(guest, false, guest == 2));
  }
  members.push_back(unnamedMember(false, false, true));
  room_ = RoomView{.code = listing.joinCode,
                   .name = listing.name,
                   .nameKey = listing.nameKey,
                   .isHost = false,
                   .listed = true,
                   .phase = RoomPhase::Connected,
                   .capacity = listing.capacity,
                   .members = std::move(members),
                   .error = {},
                   .canStart = false,
                   .canReady = true,
                   .localReady = false,
                   .mode = listing.mode,
                   .inProgress = listing.state == ListingState::InProgress,
                   .openToNewPlayers = true,
                   .coopDifficulty = std::string{SampleCoopDifficulty}};
  openedAt_ = nowSeconds;
}

void SampleRoomBackend::joinByCode(std::string_view code, double nowSeconds) {
  const std::string wanted = upper(code);
  const auto known = known_->rooms();
  const auto found = std::ranges::find(known, wanted, &RoomListing::joinCode);
  if (found == known.end()) {
    room_ = closedRoom(wanted, "wrong_code");
  } else {
    joinNow(*found, nowSeconds);
    if (room_ && room_->phase != RoomPhase::Closed) {
      // Joined by its code: as a private room would be.
      room_->listed = false;
    }
  }
  arrive(nowSeconds);
}

void SampleRoomBackend::setReady(bool ready) {
  if (!room_ || room_->isHost || !room_->canReady) {
    return;
  }
  room_->localReady = ready;
  for (RoomMember& member : room_->members) {
    if (member.local) {
      member.ready = ready;
    }
  }
  room_->phase = ready ? RoomPhase::Ready : RoomPhase::Connected;
}

std::optional<std::string> SampleRoomBackend::start() {
  return std::string{"sample_start"};
}

void SampleRoomBackend::tick(double nowSeconds) {
  if (pending_) {
    if (nowSeconds - openedAt_ < connectSeconds_) {
      return;
    }
    room_ = std::move(pending_);
    pending_.reset();
    openedAt_ = nowSeconds;
  }
  if (!room_ || !room_->isHost || room_->phase == RoomPhase::Closed) {
    return;
  }
  const double open = nowSeconds - openedAt_;
  const auto guests = static_cast<int>(room_->members.size()) - 1;
  if (guests < SampleGuests && open >= (guests + 1) * SampleGuestSeconds) {
    room_->members.push_back(sampleMember(guests + 2, false, false));
  }
  bool allReady = true;
  for (std::size_t guest = 1; guest < room_->members.size(); ++guest) {
    const double joined = static_cast<double>(guest) * SampleGuestSeconds;
    room_->members[guest].ready = open >= joined + SampleGuestSeconds;
    allReady = allReady && room_->members[guest].ready;
  }
  const bool anyGuest = room_->members.size() > 1;
  room_->canStart = anyGuest && allReady;
  room_->phase = !anyGuest ? RoomPhase::Open : allReady ? RoomPhase::Ready : RoomPhase::Connected;
}

} // namespace dwe::app
