// The lobby's coop_* commands, one handler each (CoopScreen::handle).
#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <variant>

#include "coop/lobby/CoopLobbyState.hpp"

namespace dwe::app {
namespace {

using LobbyCommandHandler = void (*)(CoopLobbyState&, const ui::UiValue&);

struct LobbyCommand {
  std::string_view name;
  LobbyCommandHandler handler;
};

void openRoom(CoopLobbyState& s, const ui::UiValue& /*value*/) {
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

// The title script sends coop_open when it reveals this view, but input can reach the command
// queue before that lifecycle command is handled (for example after restoring the title view). A
// host/join intent is sufficient to activate the lobby itself.
void hostRoom(CoopLobbyState& s, const ui::UiValue& value) {
  openLobby(s);
  s.isHost = true;
  s.localReady = true;
  s.remoteReady = false;
  s.guests.clear();
  s.lobbySent.clear();
  s.localError.clear();
  s.selectingHostStart = false;
  // The rooms screens send whether the room is public (listed); a plain coop_host is private.
  const bool* listed = std::get_if<bool>(&value);
  (void)s.connection.host(listed != nullptr && *listed);
  s.connection.phase().setOpenToNewPlayers(s.choices.openToJoin);
  publishLobby(s);
}

void joinRoom(CoopLobbyState& s, const ui::UiValue& /*value*/) {
  openLobby(s);
  s.isHost = false;
  s.localReady = false;
  s.remoteReady = false;
  s.localError.clear();
  s.selectingGuestProfile = false;
  s.connection.entry().beginJoin();
  publishLobby(s);
}

void connect(CoopLobbyState& s, const ui::UiValue& /*value*/) {
  const CoopConnection::View view = s.connection.view();
  if (!s.isHost && s.active &&
      (view == CoopConnection::View::JoinEntry || view == CoopConnection::View::Error)) {
    (void)s.connection.entry().submitJoin();
    publishLobby(s);
  }
}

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

void ready(CoopLobbyState& s, const ui::UiValue& /*value*/) {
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

// The host's choice: whether its game, once under way, takes new players (#356).
void openToJoin(CoopLobbyState& s, const ui::UiValue& value) {
  if (const bool* open = std::get_if<bool>(&value); open != nullptr && s.isHost) {
    s.choices.openToJoin = *open;
    s.choices.openToJoinChange = *open;
    s.connection.phase().setOpenToNewPlayers(*open);
    publishLobby(s);
  }
}

void pickRoam(CoopLobbyState& s, const ui::UiValue& value) {
  if (const auto* name = std::get_if<std::string>(&value);
      name != nullptr && s.isHost && !s.connection.seating().playing() &&
      (*name == CoopRoamTogether || *name == CoopRoamFree)) {
    s.choices.roam = coopRoamOf(*name);
    s.choices.roamChange = s.choices.roam;
    publishLobby(s);
  }
}

void start(CoopLobbyState& s, const ui::UiValue& /*value*/) {
  if (s.isHost && s.connection.connected() && lobbyGuestsReady(s)) {
    s.startRequested = true;
    s.selectingHostStart = true;
  }
}

// Keep a ready peer alive while the player leaves the lobby to load their save. An unfinished
// attempt is still cancelled when the page closes.
void closeRoom(CoopLobbyState& s, const ui::UiValue& /*value*/) {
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

constexpr auto LobbyCommands = std::to_array<LobbyCommand>({
    {.name = CoopOpenCommand, .handler = openRoom},
    {.name = CoopHostCommand, .handler = hostRoom},
    {.name = CoopJoinCommand, .handler = joinRoom},
    {.name = CoopConnectCommand, .handler = connect},
    {.name = CoopReadyCommand, .handler = ready},
    {.name = CoopOpenToJoinCommand, .handler = openToJoin},
    {.name = CoopRoamCommand, .handler = pickRoam},
    {.name = CoopStartCommand, .handler = start},
    {.name = CoopCloseCommand, .handler = closeRoom},
});

} // namespace

bool handleLobbyCommand(CoopLobbyState& s, const ui::UiCommand& command) {
  const auto found = std::ranges::find(LobbyCommands, command.name, &LobbyCommand::name);
  if (found == LobbyCommands.end()) {
    return false;
  }
  found->handler(s, command.value);
  return true;
}

} // namespace dwe::app
