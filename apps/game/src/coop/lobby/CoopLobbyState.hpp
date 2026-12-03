#pragma once

#include <dwe/core/error.hpp>
#include <dwe/game/coop/profile_transfer.hpp>
#include <dwe/game/coop/protocol.hpp>
#include <dwe/game/save/slots.hpp>
#include <dwe/net/rtc_peer_link.hpp>
#include <dwe/ui/ui.hpp>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "coop/lobby/CoopConnection.hpp"

namespace dwe::app {

// The lobby's commands (packages/content/packs/ui/contract.yaml names those the rooms screens
// send).
inline constexpr std::string_view CoopOpenCommand = "coop_open";
inline constexpr std::string_view CoopHostCommand = "coop_host";
inline constexpr std::string_view CoopJoinCommand = "coop_join";
inline constexpr std::string_view CoopConnectCommand = "coop_connect";
inline constexpr std::string_view CoopReadyCommand = "coop_ready";
inline constexpr std::string_view CoopOpenToJoinCommand = "coop_open_to_join";
// The host's room option before the game starts (#450): "together" or "free".
inline constexpr std::string_view CoopRoamCommand = "coop_roam";
inline constexpr std::string_view CoopStartCommand = "coop_start";
inline constexpr std::string_view CoopCloseCommand = "coop_close";

// A player in the room's lobby as the screens show it (#352): the host, each guest in, and a
// guest still on its way in.
struct CoopLobbyMember {
  game::coop::PlayerId id = game::coop::HostPlayerId;
  std::string name;
  bool host = false;
  bool ready = false;
  // On its way in: its link found the room and it has not said hello yet.
  bool arriving = false;
  // The player at this machine.
  bool local = false;
};

inline constexpr std::string_view CoopOpenToJoinSetting = "coop_open_to_join";
inline constexpr std::string_view CoopRoamSetting = "coop_roam";
inline constexpr std::string_view CoopRoamTogether = "together";
inline constexpr std::string_view CoopRoamFree = "free";
// The saved coop_roam as the room takes it (together when not chosen or unknown), and its name.
[[nodiscard]] game::coop::CoopRoam coopRoamOf(std::string_view saved);
[[nodiscard]] std::string_view coopRoamName(game::coop::CoopRoam roam);

// What the host keeps of one guest in its lobby.
struct CoopGuestLobby {
  std::uint64_t generation = 0;
  bool ready = false;
  std::optional<std::uint32_t> transferId;
  game::coop::ProfileAssembler assembler;
  std::optional<std::string> saveText;
  std::string partnerSpecies;
  // It was sent the host's world (the start, or a join while the game is under way).
  bool started = false;
  bool late = false;
};

// On a guest: the save it brought to the last room, by code, so that coming back to that room
// after a drop takes it again without asking (#356).
struct CoopBroughtSave {
  std::string code;
  std::string text;
  std::optional<game::save::SlotId> slot;
  bool backup = false;
};

// On a guest: its own save's transfer, the host's save and partner, and the host's lobby.
struct CoopGuestSide {
  std::optional<std::uint32_t> guestTransferId;
  std::optional<std::uint32_t> hostTransferId;
  game::coop::ProfileAssembler hostAssembler;
  std::optional<std::string> guestSaveText;
  std::string hostVariant;
  std::string ownVariant;
  std::optional<std::string> hostSaveText;
  std::string remotePartnerSpecies;
  std::optional<game::coop::Lobby> lobby;
  std::optional<game::coop::JoinState> remoteJoinState;
  std::optional<std::string> remoteStartText;
  std::optional<CoopBroughtSave> brought;
};

// The host's room options: who may join its game under way, its difficulty and its roam.
struct CoopRoomChoices {
  game::coop::CoopDifficulty difficulty = game::coop::CoopDifficulty::Standard;
  game::coop::CoopRoam roam = game::coop::CoopRoam::Free;
  std::optional<game::coop::CoopRoam> roamChange;
  bool openToJoin = true;
  std::optional<bool> openToJoinChange;
};

// What CoopScreen keeps (CoopLobby*.cpp work on it).
struct CoopLobbyState {
  CoopLobbyState(ui::Ui& ui, std::shared_ptr<net::RtcSettings> settings, CoopConnectionDesc desc)
      : ui{&ui}, rtc{std::move(settings)}, connection{std::move(desc)} {}

  ui::Ui* ui;
  std::shared_ptr<net::RtcSettings> rtc;
  CoopConnection connection;
  bool active = false;
  bool isHost = false;
  bool localReady = false;
  bool remoteReady = false;
  bool startRequested = false;
  bool guestProfileRequest = false;
  bool selectingGuestProfile = false;
  bool selectingHostStart = false;
  std::string localError;
  std::uint32_t nextTransferId = 1;
  // On the host: each guest in, by id, and the lobby each guest's link was last told.
  std::map<game::coop::PlayerId, CoopGuestLobby> guests;
  std::map<std::uint64_t, game::coop::Lobby> lobbySent;
  CoopGuestSide guest;
  CoopRoomChoices choices;
};

// The steps the lobby's commands, its tick and its views share.
void publishLobby(CoopLobbyState& s);
// The lobby opens (if it was not) for a host or a join intent.
void openLobby(CoopLobbyState& s);
// The lobby's command `name`; false for any other (CoopLobbyCommands.cpp).
bool handleLobbyCommand(CoopLobbyState& s, const ui::UiCommand& command);
[[nodiscard]] std::vector<CoopLobbyMember> lobbyMembersOf(const CoopLobbyState& s);
[[nodiscard]] bool lobbyGuestsReady(const CoopLobbyState& s);
[[nodiscard]] bool lobbyGameUnderway(const CoopLobbyState& s);
[[nodiscard]] bool lobbyOpenToNewPlayers(const CoopLobbyState& s);
[[nodiscard]] std::string_view guestPartnerSpecies(const CoopLobbyState& s,
                                                   game::coop::PlayerId id);
// The host's lobby follows its links (a guest in, a guest gone) and tells every guest.
void followLobbyGuests(CoopLobbyState& s);
void receiveLobbyMessages(CoopLobbyState& s);
// Sends the guest's save and readiness to the host.
[[nodiscard]] core::Result<void> sendGuestSave(CoopLobbyState& s, std::string_view saveText);
// Sends one guest the host's world: the save's chunks, then where it starts.
[[nodiscard]] core::Result<void> sendWorld(CoopLobbyState& s, game::coop::CoopLink& link,
                                           std::string_view saveText);
[[nodiscard]] core::Result<void> sendProfile(game::coop::CoopLink& link,
                                             game::coop::ProfilePayloadKind kind,
                                             std::uint32_t transferId, std::string_view saveText);
// A fresh save transfer's id, never 0 (the protocol's "none").
[[nodiscard]] std::uint32_t nextTransferId(CoopLobbyState& s);

} // namespace dwe::app
