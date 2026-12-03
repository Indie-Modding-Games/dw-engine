#include "coop/lobby/CoopLobbyRoom.hpp"

#include <algorithm>

namespace dwe::app {
namespace {

std::vector<CoopLobbyMember> hostMembers(const CoopLobbyState& s) {
  std::vector<CoopLobbyMember> members;
  members.push_back({.id = game::coop::HostPlayerId,
                     .name = {},
                     .host = true,
                     .ready = true,
                     .arriving = false,
                     .local = true});
  for (const CoopConnection::Guest& guest : s.connection.seating().guests()) {
    const auto lobby = s.guests.find(guest.id);
    members.push_back({.id = guest.id,
                       .name = guest.link->remoteName(),
                       .host = false,
                       .ready = lobby != s.guests.end() && lobby->second.ready,
                       .arriving = false,
                       .local = false});
  }
  for (const game::coop::PlayerId id : s.connection.seating().arriving()) {
    members.push_back(
        {.id = id, .name = {}, .host = false, .ready = false, .arriving = true, .local = false});
  }
  return members;
}

void seatMembers(const CoopLobbyState& s, const game::coop::Lobby& lobby, game::coop::PlayerId self,
                 std::vector<CoopLobbyMember>& members) {
  for (const game::coop::LobbySeat& seat : lobby.seats) {
    const bool local = seat.id == self;
    members.push_back({.id = seat.id,
                       .name = seat.name,
                       .host = seat.id == game::coop::HostPlayerId,
                       .ready = local ? s.localReady : seat.state == game::coop::SeatState::Ready,
                       .arriving = false,
                       .local = local});
  }
  if (std::ranges::none_of(members, &CoopLobbyMember::local)) {
    members.push_back({.id = self,
                       .name = {},
                       .host = false,
                       .ready = s.localReady,
                       .arriving = false,
                       .local = true});
  }
}

std::vector<CoopLobbyMember> guestMembers(const CoopLobbyState& s) {
  std::vector<CoopLobbyMember> members;
  if (!s.connection.connected()) {
    return members;
  }
  const game::coop::PlayerId self = s.connection.link() != nullptr
                                        ? s.connection.link()->localPlayer()
                                        : game::coop::GuestPlayerId;
  if (s.guest.lobby) {
    seatMembers(s, *s.guest.lobby, self, members);
  } else {
    // An older host, or its lobby not here yet: the host and this guest.
    members.push_back({.id = game::coop::HostPlayerId,
                       .name = s.connection.seating().remoteName(),
                       .host = true,
                       .ready = false,
                       .arriving = false,
                       .local = false});
    members.push_back({.id = self,
                       .name = {},
                       .host = false,
                       .ready = s.localReady,
                       .arriving = false,
                       .local = true});
  }
  std::ranges::sort(members, {}, &CoopLobbyMember::id);
  return members;
}

} // namespace

std::vector<CoopLobbyMember> lobbyMembersOf(const CoopLobbyState& s) {
  return s.isHost ? hostMembers(s) : guestMembers(s);
}

int CoopLobbyRoom::capacity() const {
  if (s_->isHost) {
    return s_->connection.seating().seats();
  }
  return s_->guest.lobby ? s_->guest.lobby->capacity : 2;
}

std::string CoopLobbyRoom::error() const {
  return s_->localError.empty() ? std::string{s_->connection.error()} : s_->localError;
}

void CoopRoomOptions::setOpenToJoin(bool open) {
  s_->choices.openToJoin = open;
  if (s_->isHost) {
    s_->connection.phase().setOpenToNewPlayers(open);
    publishLobby(*s_);
  }
}

void CoopRoomOptions::setCoopRoam(game::coop::CoopRoam roam) {
  if (!s_->connection.seating().playing()) {
    s_->choices.roam = roam;
    publishLobby(*s_);
  }
}

std::optional<game::coop::CoopRoam> CoopRoomOptions::coopRoam() const {
  if (s_->isHost) {
    return s_->choices.roam;
  }
  return s_->guest.lobby.has_value() ? std::optional{s_->guest.lobby->roam} : std::nullopt;
}

std::optional<game::coop::CoopDifficulty> CoopRoomOptions::coopDifficulty() const {
  if (s_->isHost) {
    return s_->choices.difficulty;
  }
  return s_->guest.lobby.has_value() ? std::optional{s_->guest.lobby->difficulty} : std::nullopt;
}

} // namespace dwe::app
