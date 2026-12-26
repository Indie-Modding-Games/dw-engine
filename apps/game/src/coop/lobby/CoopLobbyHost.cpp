// The host's side of the co-op lobby: its guests' lobby states and saves, and the host's world it
// sends them.
#include "coop/lobby/CoopLobbyHost.hpp"

#include <CoreLog.hpp>
#include <SaveFile.hpp>

#include <algorithm>
#include <span>
#include <string>
#include <utility>

#include "coop/lobby/CoopGuestProfile.hpp"
#include "coop/lobby/CoopLobbySpecies.hpp"
#include "mode_options.hpp"

namespace dwe::app {
namespace {

bool inRoom(std::span<const CoopConnection::Guest> in, game::coop::PlayerId id,
            std::uint64_t generation) {
  return std::ranges::any_of(in, [&](const CoopConnection::Guest& guest) {
    return guest.id == id && guest.generation == generation;
  });
}

game::coop::Lobby lobbyMessage(const CoopLobbyState& s) {
  game::coop::Lobby lobby{.capacity = static_cast<std::uint8_t>(s.connection.seating().seats()),
                          .seats = {}};
  for (const CoopLobbyMember& member : lobbyMembersOf(s)) {
    if (member.arriving) {
      continue;
    }
    lobby.seats.push_back(
        {.id = member.id,
         // The host's own row names it as its profile does (the screen shows "you" without it).
         .name = (member.host ? s.connection.seating().playerName() : member.name).substr(0, 64),
         .state = member.ready ? game::coop::SeatState::Ready : game::coop::SeatState::Connected});
  }
  lobby.playing = s.connection.seating().playing();
  lobby.open = s.connection.seating().openToNewPlayers();
  lobby.difficulty = s.choices.difficulty;
  lobby.roam = s.choices.roam;
  for (game::modes::OptionPin& option : hostedOptions(*s.ui)) {
    lobby.options.push_back({.name = std::move(option.option), .value = std::move(option.value)});
  }
  return lobby;
}

// Every guest still in the lobby hears who is in the room whenever that changes.
void tellGuests(CoopLobbyState& s, std::span<const CoopConnection::Guest> in) {
  const game::coop::Lobby lobby = lobbyMessage(s);
  for (const CoopConnection::Guest& guest : in) {
    if (s.connection.handover().linkInPlay(guest.generation)) {
      continue;
    }
    const auto sent = s.lobbySent.find(guest.generation);
    if (sent != s.lobbySent.end() && sent->second == lobby) {
      continue;
    }
    if (guest.link->send(game::coop::Message{lobby})) {
      s.lobbySent[guest.generation] = lobby;
    }
  }
}

const CoopGuestLobby* lobbyOf(const CoopLobbyState& s, game::coop::PlayerId id) {
  const auto found = s.guests.find(id);
  return found != s.guests.end() ? &found->second : nullptr;
}

} // namespace

void followLobbyGuests(CoopLobbyState& s) {
  const auto in = s.connection.seating().guests();
  // A guest gone (left, dropped) takes its lobby state with it; a new link for an id is a new
  // guest.
  std::erase_if(s.guests, [&](const auto& entry) {
    const bool gone = !inRoom(in, entry.first, entry.second.generation);
    if (gone) {
      s.species.leave(entry.first);
    }
    return gone;
  });
  for (const CoopConnection::Guest& guest : in) {
    if (!s.guests.contains(guest.id)) {
      s.guests[guest.id].generation = guest.generation;
      s.species.join(guest.id);
    }
  }
  std::erase_if(s.lobbySent, [&](const auto& entry) {
    return std::ranges::none_of(
        in, [&](const CoopConnection::Guest& guest) { return guest.generation == entry.first; });
  });
  const bool anyReady = lobbyGuestsReady(s);
  if (anyReady != s.remoteReady) {
    s.remoteReady = anyReady;
    s.connection.phase().markRoomReady(anyReady);
  }
  tellGuests(s, in);
}

bool lobbyGuestsReady(const CoopLobbyState& s) {
  if (!s.isHost) {
    return false;
  }
  const auto in = s.connection.seating().guests();
  return !in.empty() && std::ranges::all_of(in, [&](const CoopConnection::Guest& guest) {
    const CoopGuestLobby* lobby = lobbyOf(s, guest.id);
    return lobby != nullptr && lobby->ready && lobby->saveText.has_value();
  });
}

std::string_view guestPartnerSpecies(const CoopLobbyState& s, game::coop::PlayerId id) {
  const CoopGuestLobby* lobby = lobbyOf(s, id);
  return lobby != nullptr ? std::string_view{lobby->partnerSpecies} : std::string_view{};
}

core::Result<void> sendWorld(CoopLobbyState& s, game::coop::CoopLink& link,
                             std::string_view saveText) {
  const auto save = game::save::parseSaveFile(saveText);
  if (!save) {
    return std::unexpected{save.error()};
  }
  if (save->header.summary.map.empty()) {
    return core::fail("the host save has no map");
  }
  const std::uint32_t transferId = nextTransferId(s);
  if (auto sent = sendProfile(link, game::coop::ProfilePayloadKind::HostSave, transferId, saveText);
      !sent) {
    return sent;
  }
  return link.send(game::coop::Message{game::coop::JoinState{
      .mapId = save->header.summary.map,
      .saveTransferId = transferId,
      .saveChunkCount = static_cast<std::uint16_t>(game::coop::profileChunkCount(saveText.size())),
      .entities = {}}});
}

std::string CoopLobbyHost::guestName(game::coop::PlayerId id) const {
  for (const CoopConnection::Guest& guest : s_->connection.seating().guests()) {
    if (guest.id == id) {
      return guest.link->remoteName();
    }
  }
  return {};
}

std::string CoopLobbyHost::saveModeOf(game::coop::PlayerId id) const {
  const CoopGuestLobby* lobby = lobbyOf(*s_, id);
  return lobby != nullptr && lobby->saveText ? coopSaveMode(*lobby->saveText) : std::string{};
}

std::vector<game::coop::PlayerId> CoopLobbyHost::guestsWaitingForWorld() const {
  std::vector<game::coop::PlayerId> out;
  if (!s_->isHost || !s_->connection.seating().playing()) {
    return out;
  }
  for (const CoopConnection::Guest& guest : s_->connection.seating().guests()) {
    const CoopGuestLobby* lobby = lobbyOf(*s_, guest.id);
    if (lobby != nullptr && lobby->ready && lobby->saveText && !lobby->started) {
      out.push_back(guest.id);
    }
  }
  return out;
}

bool CoopLobbyHost::guestStarted(game::coop::PlayerId id) const {
  const CoopGuestLobby* lobby = lobbyOf(*s_, id);
  return lobby != nullptr && lobby->started;
}

bool CoopLobbyHost::joinedLate(game::coop::PlayerId id) const {
  const CoopGuestLobby* lobby = lobbyOf(*s_, id);
  return lobby != nullptr && lobby->late;
}

core::Result<void> CoopLobbyHost::sendJoinInProgress(game::coop::PlayerId id,
                                                     std::string_view saveText) {
  const auto lobby = s_->guests.find(id);
  if (!s_->isHost || !s_->connection.seating().playing() || lobby == s_->guests.end() ||
      lobby->second.started) {
    return core::fail("no guest waits for the game under way");
  }
  for (const CoopConnection::Guest& guest : s_->connection.seating().guests()) {
    if (guest.id != id) {
      continue;
    }
    if (auto sent = sendWorld(*s_, *guest.link, saveText); !sent) {
      return sent;
    }
    lobby->second.started = true;
    lobby->second.late = true;
    core::logInfo("coop: player {} joins the game under way", id);
    return {};
  }
  return core::fail("the guest left");
}

core::Result<void> CoopLobbyHost::sendHostStart(std::string_view saveText) {
  const auto in = s_->connection.seating().guests();
  if (!s_->selectingHostStart || !s_->isHost || !lobbyGuestsReady(*s_) || in.empty()) {
    return core::fail("the host cannot start this room yet");
  }
  // The guests hear the host's partner before the world that shows it.
  if (const auto own = extractCoopGuestPartnerProfile(saveText); own) {
    CoopLobbySpecies species{*s_};
    species.bring(own->species);
    species.flush();
  }
  // Every guest gets the host's world.
  for (const CoopConnection::Guest& guest : in) {
    if (auto sent = sendWorld(*s_, *guest.link, saveText); !sent) {
      return sent;
    }
    s_->guests[guest.id].started = true;
  }
  s_->selectingHostStart = false;
  s_->connection.phase().markRoomPlaying();
  return {};
}

} // namespace dwe::app
