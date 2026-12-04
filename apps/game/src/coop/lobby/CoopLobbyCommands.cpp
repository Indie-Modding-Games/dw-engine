// The lobby's coop_* commands, one route each (CoopLobbyCommands::routes).
#include "coop/lobby/CoopLobbyCommands.hpp"

#include <string_view>

namespace dwe::app {
namespace {

void unready(CoopLobbyState& s) {
  if (const auto sent = s.connection.link()->send(game::coop::Message{game::coop::Ready{false}});
      sent) {
    s.localReady = false;
    s.connection.phase().markRoomReady(false);
    s.localError.clear();
  } else {
    s.localError = sent.error().message;
  }
}

} // namespace

void CoopLobbyCommands::open() {
  CoopLobbyState& s = *s_;
  s.connection.open();
  s.active = true;
  s.isHost = false;
  s.localReady = false;
  s.remoteReady = false;
  s.startRequested = false;
  s.guestProfileRequest = false;
  s.selectingGuestProfile = false;
  s.selectingHostStart = false;
  CoopGuestSide& guest = s.guest;
  guest.guestTransferId.reset();
  guest.hostTransferId.reset();
  guest.guestSaveText.reset();
  guest.hostSaveText.reset();
  guest.remotePartnerSpecies.clear();
  guest.remoteJoinState.reset();
  guest.remoteStartText.reset();
  guest.hostAssembler.reset();
  guest.lobby.reset();
  s.guests.clear();
  s.lobbySent.clear();
  s.localError.clear();
  publishLobby(s);
}

void CoopLobbyCommands::host(bool listed) {
  CoopLobbyState& s = *s_;
  openLobby(s);
  s.isHost = true;
  s.localReady = true;
  s.remoteReady = false;
  s.guests.clear();
  s.lobbySent.clear();
  s.localError.clear();
  s.selectingHostStart = false;
  // The rooms screens send whether the room is public (listed); a plain coop_host is private.
  (void)s.connection.host(listed);
  s.connection.phase().setOpenToNewPlayers(s.choices.openToJoin);
  publishLobby(s);
}

void CoopLobbyCommands::join() {
  CoopLobbyState& s = *s_;
  openLobby(s);
  s.isHost = false;
  s.localReady = false;
  s.remoteReady = false;
  s.localError.clear();
  s.selectingGuestProfile = false;
  s.connection.entry().beginJoin();
  publishLobby(s);
}

void CoopLobbyCommands::connect() {
  CoopLobbyState& s = *s_;
  const CoopConnection::View view = s.connection.view();
  if (!s.isHost && s.active &&
      (view == CoopConnection::View::JoinEntry || view == CoopConnection::View::Error)) {
    (void)s.connection.entry().submitJoin();
    publishLobby(s);
  }
}

void CoopLobbyCommands::ready() {
  CoopLobbyState& s = *s_;
  if (s.isHost || !s.connection.connected() || s.connection.link() == nullptr) {
    return;
  }
  if (s.localReady) {
    unready(s);
  } else {
    s.selectingGuestProfile = true;
    s.guestProfileRequest = true;
  }
  publishLobby(s);
}

void CoopLobbyCommands::openToJoin(bool open) {
  CoopLobbyState& s = *s_;
  if (s.isHost) {
    s.choices.openToJoin = open;
    s.choices.openToJoinChange = open;
    s.connection.phase().setOpenToNewPlayers(open);
    publishLobby(s);
  }
}

void CoopLobbyCommands::pickRoam(std::string_view name) {
  CoopLobbyState& s = *s_;
  if (s.isHost && !s.connection.seating().playing() &&
      (name == CoopRoamTogether || name == CoopRoamFree)) {
    s.choices.roam = coopRoamOf(name);
    s.choices.roamChange = s.choices.roam;
    publishLobby(s);
  }
}

void CoopLobbyCommands::start() {
  CoopLobbyState& s = *s_;
  if (s.isHost && s.connection.connected() && lobbyGuestsReady(s)) {
    s.startRequested = true;
    s.selectingHostStart = true;
  }
}

void CoopLobbyCommands::close() {
  CoopLobbyState& s = *s_;
  if (!s.connection.connected()) {
    s.connection.close();
  }
  s.active = false;
  s.localReady = false;
  s.remoteReady = false;
  s.startRequested = false;
  s.guestProfileRequest = false;
  s.selectingGuestProfile = false;
  s.selectingHostStart = false;
  publishLobby(s);
}

} // namespace dwe::app
