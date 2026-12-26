#pragma once

#include <CoopLink.hpp>
#include <Ui.hpp>

#include <functional>
#include <memory>
#include <string>
#include <string_view>

#include "coop/lobby/CoopConnection.hpp"
#include "coop/lobby/CoopLobbyCommands.hpp"
#include "coop/lobby/CoopLobbyGuest.hpp"
#include "coop/lobby/CoopLobbyHost.hpp"
#include "coop/lobby/CoopLobbyRoom.hpp"
#include "coop/lobby/CoopLobbySpecies.hpp"
#include "coop/lobby/CoopLobbyState.hpp"
#include "options.hpp"

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::app {

// The signaling server the co-op rooms use: --versus-server, else the packs' network config; empty
// when neither names one.
std::string coopSignalServer(const assets::VirtualFileSystem& files, const Options& options);

// The main-menu cooperative lobby: creates or joins a WebRTC room and keeps the validated coop
// handshake alive. The connected links are exposed for the gameplay bridges to attach next
// (connection). The host keeps each guest's lobby state (its ready mark, the save it brings and its
// partner) by player id and tells every guest who is in the room (#352): host() and guest() are
// the two sides, lobby() the room as the screens show it and options() the host's choices.
class CoopScreen {
public:
  // It tells the co-op glue what happens on `events` (CoopLobbyEvents.hpp).
  CoopScreen(const assets::VirtualFileSystem& files, const Options& options, ui::Ui& ui,
             modules::EventBus& events);
  // The lobby over the rooms `connection` makes (the tests' simulated links) instead of WebRTC.
  CoopScreen(CoopConnectionDesc connection, ui::Ui& ui, modules::EventBus& events);
  // The lobby's commands (CoopLobbyCommands::routes) and the host's room options.
  [[nodiscard]] CoopLobbyCommands commands() { return CoopLobbyCommands{state_}; }
  [[nodiscard]] bool takesText() const {
    return state_.active && state_.connection.view() == CoopConnection::View::JoinEntry;
  }
  void type(std::string_view text, bool enter);
  void tick(double nowSeconds);
  [[nodiscard]] bool active() const { return state_.active; }
  [[nodiscard]] bool isHost() const { return state_.isHost; }
  [[nodiscard]] CoopConnection& connection() { return state_.connection; }
  void reportError(std::string message);
  // The rooms screen's steps (OnlineCoopRoom: CoopRoomBackend): the same as the coop_* commands,
  // except that a code joins at once and leaving closes even a connected room.
  void joinCode(std::string_view code);
  void leave();
  // Says goodbye and leaves the directory, waiting at most `budgetSeconds` on the clock `now`.
  void shutDown(const std::function<double()>& now, double budgetSeconds);
  [[nodiscard]] CoopLobbyHost host() { return CoopLobbyHost{state_}; }
  [[nodiscard]] CoopLobbyGuest guest() { return CoopLobbyGuest{state_}; }
  [[nodiscard]] CoopLobbyRoom lobby() const { return CoopLobbyRoom{state_}; }
  [[nodiscard]] CoopRoomOptions options() { return CoopRoomOptions{state_}; }
  [[nodiscard]] CoopLobbySpecies species() { return CoopLobbySpecies{state_}; }

private:
  CoopScreen(ui::Ui& ui, modules::EventBus& events, const assets::VirtualFileSystem& files,
             const Options& options, std::shared_ptr<net::RtcSettings> settings);

  CoopLobbyState state_;
};

} // namespace dwe::app
