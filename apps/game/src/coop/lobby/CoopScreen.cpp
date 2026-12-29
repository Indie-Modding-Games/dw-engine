#include "coop/lobby/CoopScreen.hpp"

#include <CoreLog.hpp>
#include <OnlineContent.hpp>
#include <RtcPeerLink.hpp>
#include <Ruleset.hpp>
#include <VersusNetwork.hpp>

#include <algorithm>
#include <chrono>
#include <memory>
#include <thread>
#include <utility>

namespace dwe::app {
namespace {
void identify(CoopConnectionDesc& desc, const assets::VirtualFileSystem& files,
              const std::string& ruleset) {
  if (auto rules = ruleset::loadRuleset(files, ruleset); rules) {
    if (auto content = session::onlineContentOf(*rules, files); content) {
      desc.identity.contentHash = std::move(content->hash);
      desc.species = std::move(content->species);
    } else {
      desc.configurationError = "content_identity_unavailable";
    }
  } else {
    desc.configurationError = "ruleset_unavailable";
  }
  desc.compat = net::compatKey("coop", desc.identity.gameVersion, desc.identity.contentHash);
}

CoopConnectionDesc connectionDesc(const assets::VirtualFileSystem& files, const Options& options,
                                  const std::shared_ptr<net::RtcSettings>& settings) {
  if (auto config = game::versus::loadNetworkConfig(files); config) {
    settings->iceServers = std::move(config->iceServers);
  }
  settings->signalServer = coopSignalServer(files, options);
  // A co-op room seats its host and up to three guests (#352).
  settings->seats = static_cast<int>(game::coop::MaxPlayers);
  // The settings are shared: the online profile's «relay only» changes them for the next room.
  return {.identity = {.gameVersion = DWE_GAME_VERSION, .contentHash = {}},
          .species = {},
          .configurationError = {},
          .identify = [&files, ruleset = options.ruleset](
                          CoopConnectionDesc& desc) { identify(desc, files, ruleset); },
          .host =
              [settings](const std::optional<net::PublicHost>& listing) {
                return net::RtcPeerLink::host(*settings, net::openWebSocket, listing);
              },
          .join =
              [settings](std::string_view code) {
                return net::RtcPeerLink::join(*settings, code, net::openWebSocket);
              },
          .seat =
              [settings](std::string_view code, std::string_view token, int taken) {
                return net::RtcPeerLink::hostSeat(*settings, code, token, taken,
                                                  net::openWebSocket);
              },
          .seats = settings->seats,
          .compat = {},
          .signalServer = settings->signalServer,
          .open = net::openWebSocket};
}
} // namespace

std::string coopSignalServer(const assets::VirtualFileSystem& files, const Options& options) {
  if (!options.versusServer.empty()) {
    return options.versusServer;
  }
  if (auto config = game::versus::loadNetworkConfig(files); config) {
    return std::move(config->signalServer);
  }
  return {};
}

CoopScreen::CoopScreen(const assets::VirtualFileSystem& files, const Options& options, ui::Ui& ui,
                       modules::EventBus& events)
    : CoopScreen{ui, events, files, options, std::make_shared<net::RtcSettings>()} {}

CoopScreen::CoopScreen(CoopConnectionDesc connection, ui::Ui& ui, modules::EventBus& events)
    : state_{ui, events, std::make_shared<net::RtcSettings>(), std::move(connection)} {}

CoopScreen::CoopScreen(ui::Ui& ui, modules::EventBus& events,
                       const assets::VirtualFileSystem& files, const Options& options,
                       std::shared_ptr<net::RtcSettings> settings)
    : state_{ui, events, settings, connectionDesc(files, options, settings)} {}

void CoopScreen::type(std::string_view text, bool enter) {
  if (!takesText()) {
    return;
  }
  state_.connection.entry().type(text, enter);
  publishLobby(state_);
}

namespace {

// Back in the room it dropped out of, while its game is under way: the save it brought takes it
// back in without asking again (#356).
void rejoinWithBrought(CoopLobbyState& s) {
  const CoopConnection& connection = s.connection;
  const auto& brought = s.guest.brought;
  if (s.isHost || s.localReady || !connection.connected() || !connection.seating().returning() ||
      !brought || brought->code != connection.code() || !s.guest.lobby || !s.guest.lobby->playing) {
    return;
  }
  const std::string text = brought->text;
  if (auto sent = sendGuestSave(s, text); !sent) {
    s.localError = sent.error().message;
  } else {
    core::logInfo("coop: back in the room, rejoining its game with the save brought before");
  }
}

} // namespace

void CoopScreen::tick(double nowSeconds) {
  constexpr double MillisPerSecond = 1000.0;
  const net::Millis now{static_cast<std::int64_t>(nowSeconds * MillisPerSecond)};
  CoopConnection& connection = state_.connection;
  if (connection.link() == nullptr || connection.view() == CoopConnection::View::Closed) {
    // A room that just closed may still be saying goodbye and telling the directory.
    connection.phase().settle(now);
    return;
  }
  connection.tick(now);
  if (state_.isHost) {
    followLobbyGuests(state_);
  }
  receiveLobbyMessages(state_);
  rejoinWithBrought(state_);
  species().flush();
  if (state_.active) {
    publishLobby(state_);
  }
}

void openConnection(CoopLobbyState& s) {
  s.connection.open();
  if (auto installed = s.connection.player().takeSpecies(); !installed.empty()) {
    s.species = game::coop::SpeciesDesk{std::move(installed)};
  }
}

void openLobby(CoopLobbyState& s) {
  if (!s.active) {
    openConnection(s);
    s.active = true;
  }
}

void openLobbyToJoin(CoopLobbyState& s) {
  openLobby(s);
  s.isHost = false;
  s.localReady = false;
  s.remoteReady = false;
  s.localError.clear();
  s.species.open(game::coop::GuestPlayerId);
  s.warnedOf.clear();
  s.selectingGuestProfile = false;
  s.connection.entry().beginJoin();
}

void CoopScreen::joinCode(std::string_view code) {
  CoopLobbyState& s = state_;
  openLobbyToJoin(s);
  (void)s.connection.join(code);
  publishLobby(s);
}

void CoopScreen::leave() {
  CoopLobbyState& s = state_;
  s.connection.close();
  s.active = false;
  s.isHost = false;
  s.localReady = false;
  s.remoteReady = false;
  s.selectingGuestProfile = false;
  s.selectingHostStart = false;
  s.localError.clear();
  s.guest.guestSaveText.reset();
  s.guest.hostSaveText.reset();
  s.guest.lobby.reset();
  s.guests.clear();
  s.lobbySent.clear();
  // A start the room had prepared goes with it.
  s.guest.remoteJoinState.reset();
  s.species.open(game::coop::HostPlayerId);
  s.warnedOf.clear();
  publishLobby(s);
}

void CoopScreen::shutDown(const std::function<double()>& now, double budgetSeconds) {
  constexpr double MillisPerSecond = 1000.0;
  constexpr auto Step = std::chrono::milliseconds{10};
  CoopConnection& connection = state_.connection;
  connection.close();
  const double end = now() + budgetSeconds;
  while (!connection.phase().settled() && now() < end) {
    connection.phase().settle(net::Millis{static_cast<std::int64_t>(now() * MillisPerSecond)});
    std::this_thread::sleep_for(Step);
  }
}

void CoopScreen::reportError(std::string message) {
  state_.localError = std::move(message);
  publishLobby(state_);
}

void publishLobby(CoopLobbyState& s) {
  ui::Ui& ui = *s.ui;
  const CoopConnection& connection = s.connection;
  ui.setSetting("coop.view", std::string{coopConnectionViewName(connection.view())});
  ui.setSetting("coop.code", connection.code());
  ui.setSetting("coop.typed", s.connection.entry().typed());
  ui.setSetting("coop.error",
                s.localError.empty() ? std::string{connection.error()} : s.localError);
  ui.setSetting("coop.role", std::string{s.isHost ? "host" : "guest"});
  ui.setSetting("coop.connected", connection.connected());
  ui.setSetting("coop.local_ready", s.localReady);
  ui.setSetting("coop.remote_ready", s.isHost ? lobbyGuestsReady(s) : s.remoteReady);
  ui.setSetting("coop.can_start", lobbyGuestsReady(s));
  ui.setSetting("coop.in_progress", lobbyGameUnderway(s));
  ui.setSetting("coop.open_to_join", lobbyOpenToNewPlayers(s));
}

bool lobbyGameUnderway(const CoopLobbyState& s) {
  return s.isHost ? s.connection.seating().playing()
                  : s.guest.lobby.has_value() && s.guest.lobby->playing;
}

bool lobbyOpenToNewPlayers(const CoopLobbyState& s) {
  return s.isHost ? s.connection.seating().openToNewPlayers()
                  : !s.guest.lobby.has_value() || s.guest.lobby->open;
}

game::coop::CoopRoam coopRoamOf(std::string_view saved) {
  return saved == CoopRoamTogether ? game::coop::CoopRoam::Together : game::coop::CoopRoam::Free;
}

std::string_view coopRoamName(game::coop::CoopRoam roam) {
  return roam == game::coop::CoopRoam::Free ? CoopRoamFree : CoopRoamTogether;
}

core::Result<void> sendProfile(game::coop::CoopLink& link, game::coop::ProfilePayloadKind kind,
                               std::uint32_t transferId, std::string_view saveText) {
  if (saveText.empty() || saveText.size() > game::coop::MaxProfileBytes) {
    return core::fail("cooperative save profile is empty, too large, or disconnected");
  }
  const auto* begin = reinterpret_cast<const std::uint8_t*>(saveText.data());
  const std::size_t count = game::coop::profileChunkCount(saveText.size());
  for (std::size_t index = 0; index < count; ++index) {
    const std::size_t offset = index * game::coop::MaxProfileChunkBytes;
    const std::size_t size = std::min(game::coop::MaxProfileChunkBytes, saveText.size() - offset);
    game::coop::ProfileChunk chunk{.transferId = transferId,
                                   .index = static_cast<std::uint16_t>(index),
                                   .count = static_cast<std::uint16_t>(count),
                                   .kind = kind,
                                   .bytes = net::Bytes{begin + offset, begin + offset + size}};
    if (auto sent = link.send(game::coop::Message{std::move(chunk)}); !sent) {
      return sent;
    }
  }
  return {};
}

std::uint32_t nextTransferId(CoopLobbyState& s) {
  if (s.nextTransferId == 0) {
    ++s.nextTransferId;
  }
  return s.nextTransferId++;
}

} // namespace dwe::app
