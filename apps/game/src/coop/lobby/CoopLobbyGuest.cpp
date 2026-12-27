// A guest's side of the co-op lobby, and what every lobby reads from its links: the saves that
// come in chunks, the host's lobby and where the host's world starts.
#include "coop/lobby/CoopLobbyGuest.hpp"

#include <CoreLog.hpp>
#include <SaveFile.hpp>

#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "coop/lobby/CoopGuestProfile.hpp"
#include "coop/lobby/CoopLobbyEvents.hpp"
#include "coop/lobby/CoopLobbySpecies.hpp"

namespace dwe::app {
namespace {

// A whole save came in: its text and the partner it brings (drawn beside its player in play).
struct ArrivedSave {
  std::string text;
  std::string species;
};

ArrivedSave arrivedSave(const net::Bytes& bytes) {
  std::string text{reinterpret_cast<const char*>(bytes.data()), bytes.size()};
  std::string species;
  if (auto profile = extractCoopGuestPartnerProfile(text); profile) {
    species = profile->species;
  } else {
    core::logWarning("coop: the other player's partner cannot be shown: {}",
                     profile.error().message);
  }
  return {.text = std::move(text), .species = std::move(species)};
}

// One chunk of a save transfer into its assembler; the whole save once its last chunk is in.
std::optional<ArrivedSave> assemble(game::coop::ProfileAssembler& assembler,
                                    std::optional<std::uint32_t>& transferId,
                                    const game::coop::ProfileChunk& chunk) {
  if (!transferId || *transferId != chunk.transferId) {
    if (const auto begun = assembler.begin(chunk.transferId, chunk.count, chunk.kind); !begun) {
      transferId.reset();
      return std::nullopt;
    }
    transferId = chunk.transferId;
  }
  const auto assembled = assembler.push(chunk);
  if (!assembled) {
    assembler.reset();
    transferId.reset();
    return std::nullopt;
  }
  return *assembled ? std::optional{arrivedSave(**assembled)} : std::nullopt;
}

void receiveChunk(CoopLobbyState& s, const game::coop::ProfileChunk& chunk, CoopGuestLobby* guest) {
  if (guest != nullptr && chunk.kind == game::coop::ProfilePayloadKind::GuestSave) {
    if (auto save = assemble(guest->assembler, guest->transferId, chunk)) {
      guest->partnerSpecies = std::move(save->species);
      guest->saveText = std::move(save->text);
    }
  } else if (guest == nullptr && chunk.kind == game::coop::ProfilePayloadKind::HostSave) {
    if (auto save = assemble(s.guest.hostAssembler, s.guest.hostTransferId, chunk)) {
      s.guest.remotePartnerSpecies = std::move(save->species);
      s.guest.hostSaveText = std::move(save->text);
    }
  }
}

void receiveOne(CoopLobbyState& s, const game::coop::Message& message, game::coop::PlayerId from,
                CoopGuestLobby* guest) {
  if (const auto* ready = std::get_if<game::coop::Ready>(&message);
      ready != nullptr && guest != nullptr) {
    guest->ready = ready->ready && guest->saveText.has_value();
  } else if (const auto* chunk = std::get_if<game::coop::ProfileChunk>(&message)) {
    receiveChunk(s, *chunk, guest);
  } else if (const auto* state = std::get_if<game::coop::JoinState>(&message);
             state != nullptr && guest == nullptr) {
    s.guest.remoteJoinState = *state;
  } else if (const auto* lobby = std::get_if<game::coop::Lobby>(&message);
             lobby != nullptr && guest == nullptr) {
    s.guest.lobby = *lobby;
  } else {
    s.species.receive(from, message);
  }
}

void completeRemoteStart(CoopLobbyState& s) {
  CoopGuestSide& g = s.guest;
  if (s.isHost || !g.remoteJoinState || !g.hostSaveText || !g.guestSaveText || !g.hostTransferId ||
      *g.hostTransferId != g.remoteJoinState->saveTransferId) {
    return;
  }
  auto combined = hostWorldWithGuestPartner(*g.hostSaveText, *g.guestSaveText);
  if (!combined) {
    s.localError = combined.error().message;
    return;
  }
  const auto parsed = game::save::parseSaveFile(*combined);
  if (!parsed || parsed->header.summary.map != g.remoteJoinState->mapId) {
    s.localError = parsed ? "host_save_map_mismatch" : parsed.error().message;
    return;
  }
  s.events->publish(CoopHostWorldArrived{.saveText = std::move(*combined)});
  g.hostVariant = coopSaveMode(*g.hostSaveText);
  g.ownVariant = coopSaveMode(*g.guestSaveText);
  // One game per JoinState: once the link comes back from the game, the same state must not start
  // the host's world again (after the host left, that game would come back over the title).
  g.remoteJoinState.reset();
  s.connection.phase().markRoomPlaying();
}

// `guest` is the host's lobby state of the guest `from` at the other end; none on a guest.
void receiveFrom(CoopLobbyState& s, game::coop::CoopLink& link, game::coop::PlayerId from,
                 CoopGuestLobby* guest) {
  while (auto message = link.receive()) {
    receiveOne(s, *message, from, guest);
  }
  if (guest == nullptr) {
    completeRemoteStart(s);
  }
}

} // namespace

void receiveLobbyMessages(CoopLobbyState& s) {
  if (s.isHost) {
    for (const CoopConnection::Guest& guest : s.connection.seating().guests()) {
      if (!s.connection.handover().linkInPlay(guest.generation)) {
        receiveFrom(s, *guest.link, guest.id, &s.guests[guest.id]);
      }
    }
    return;
  }
  if (s.connection.link() != nullptr && !s.connection.handover().linkInPlay()) {
    receiveFrom(s, *s.connection.link(), game::coop::HostPlayerId, nullptr);
  }
}

core::Result<void> sendGuestSave(CoopLobbyState& s, std::string_view saveText) {
  game::coop::CoopLink* link = s.connection.link();
  if (link == nullptr) {
    return core::fail("the guest is not in a room");
  }
  // Its partner's species goes first: the host's start knows of it once the guest is ready.
  if (const auto own = extractCoopGuestPartnerProfile(saveText); own) {
    CoopLobbySpecies species{s};
    species.bring(own->species, true);
    species.flush();
  }
  const std::uint32_t transferId = nextTransferId(s);
  if (auto sent =
          sendProfile(*link, game::coop::ProfilePayloadKind::GuestSave, transferId, saveText);
      !sent) {
    return sent;
  }
  s.guest.guestSaveText = std::string{saveText};
  s.guest.guestTransferId = transferId;
  if (auto sent = link->send(game::coop::Message{game::coop::Ready{true}}); !sent) {
    return sent;
  }
  s.localReady = true;
  s.connection.phase().markRoomReady(true);
  auto& brought = s.guest.brought;
  brought = CoopBroughtSave{.code = s.connection.code(),
                            .text = std::string{saveText},
                            .slot = brought ? brought->slot : std::nullopt,
                            .backup = brought && brought->backup};
  return {};
}

std::vector<game::modes::OptionPin> CoopLobbyGuest::hostOptions() const {
  std::vector<game::modes::OptionPin> options;
  if (s_->guest.lobby) {
    for (const game::coop::HostOption& option : s_->guest.lobby->options) {
      options.push_back({.option = option.name, .value = option.value});
    }
  }
  return options;
}

std::string_view CoopLobbyGuest::remotePartnerSpecies() const {
  if (!s_->isHost) {
    return s_->guest.remotePartnerSpecies;
  }
  const auto in = s_->connection.seating().guests();
  return in.empty() ? std::string_view{} : guestPartnerSpecies(*s_, in.front().id);
}

core::Result<void> CoopLobbyGuest::provideGuestSave(std::string_view saveText,
                                                    game::save::SlotId slot, bool backup) {
  if (!s_->selectingGuestProfile || s_->isHost || s_->connection.link() == nullptr) {
    return core::fail("the guest profile was not requested by this room");
  }
  if (const auto profile = extractCoopGuestPartnerProfile(saveText); !profile) {
    return std::unexpected{profile.error()};
  }
  if (auto sent = sendGuestSave(*s_, saveText); !sent) {
    return sent;
  }
  // sendGuestSave keeps the save it sent as the one to bring home.
  if (s_->guest.brought) {
    s_->guest.brought->slot = slot;
    s_->guest.brought->backup = backup;
  }
  s_->selectingGuestProfile = false;
  s_->localError.clear();
  // Back to the room the player readied in (ui/online_room).
  s_->ui->show("online_room", true);
  publishLobby(*s_);
  return {};
}

std::optional<CoopGuestHome::Home> CoopLobbyGuest::broughtHome() const {
  const auto& brought = s_->guest.brought;
  if (s_->isHost || !brought || !brought->slot) {
    return std::nullopt;
  }
  return CoopGuestHome::Home{
      .slot = *brought->slot, .backup = brought->backup, .text = brought->text};
}

void CoopLobbyGuest::keepBrought(std::string text) {
  if (auto& brought = s_->guest.brought) {
    brought->text = std::move(text);
    brought->backup = false;
  }
}

std::string CoopLobbyGuest::droppedFrom() const {
  const game::coop::CoopLink* link = s_->connection.link();
  if (s_->isHost || link == nullptr || link->phase() != game::coop::LinkPhase::Failed) {
    return {};
  }
  // The route went quiet or broke (not the host's own goodbye): the seat waits for it.
  const auto failure = link->failure();
  if (failure != game::coop::LinkFailure::Silence &&
      failure != game::coop::LinkFailure::Disconnected) {
    return {};
  }
  return s_->connection.code();
}

} // namespace dwe::app
