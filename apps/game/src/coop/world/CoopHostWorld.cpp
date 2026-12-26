#include "coop/world/CoopHostWorld.hpp"

#include <CoreLog.hpp>

#include <algorithm>
#include <utility>

#include "coop/world/CoopRiders.hpp"

namespace dwe::app {

namespace {

namespace coop = game::coop;

} // namespace

std::optional<coop::PlayerId> CoopHostWorld::join(std::string name, std::string partner,
                                                  net::Millis now,
                                                  std::optional<coop::PlayerId> as) {
  coop::WorldAuthority& authority = state_.authority;
  const auto id = authority.join(std::move(name), std::move(partner), now, as);
  if (id) {
    core::logInfo("coop: player {} joined the session ({} players)", *id, authority.size());
    auto& seats = state_.roaming.seats;
    if (const auto seat = seats.find(*id); seat != seats.end()) {
      state_.roaming.returning.insert_or_assign(*id, std::move(seat->second));
      seats.erase(seat);
    }
  }
  return id;
}

void CoopHostFreeRoam::keepSeats(std::span<const coop::PlayerId> held) {
  std::erase_if(s_->roaming.seats,
                [&](const auto& seat) { return !std::ranges::contains(held, seat.first); });
}

void CoopHostWorld::leave(coop::PlayerId id) {
  coop::WorldAuthority& authority = state_.authority;
  CoopHostRoaming& roaming = state_.roaming;
  if (const coop::PlayerRecord* record = authority.find(id);
      record != nullptr && id != coop::HostPlayerId && authority.roam() == coop::CoopRoam::Free &&
      record->pose && record->pose->mapId != authority.worldMap()) {
    roaming.seats.insert_or_assign(id, *record->pose);
  } else {
    roaming.seats.erase(id);
  }
  roaming.returning.erase(id);
  roaming.movedEpoch.erase(id);
  std::erase_if(state_.asks.travels, [id](const auto& travel) { return travel.first == id; });
  if (authority.leave(id)) {
    core::logInfo("coop: player {} left the session ({} players)", id, authority.size());
  }
  forgetTracks(state_, id);
  state_.bodies.placed.erase(id);
  state_.bodies.verdicts.erase(id);
  roaming.whereabouts.erase(id);
  roaming.heardPace.erase(id);
  roaming.states.erase(id);
  roaming.sharing.erase(id);
  roaming.editsSentFor.erase(id);
  roaming.groundSentFor.erase(id);
  roaming.maps.leave(id);
  state_.ledger.leave(id);
  state_.sync.synced.erase(id);
  std::erase_if(state_.asks.world, [id](const auto& ask) { return ask.first == id; });
  std::erase_if(state_.asks.claims, [id](const auto& claim) { return claim.first == id; });
  state_.asks.lastClaim.erase(id);
}

void CoopHostWorld::setPartner(coop::PlayerId id, std::string species) {
  if (const coop::PlayerRecord* record = state_.authority.find(id);
      record != nullptr && record->partnerSpecies != species) {
    core::logInfo("coop: player {}'s partner is now {}", id, species);
    state_.authority.setPartner(id, std::move(species));
  }
}

void CoopHostWorld::receive(coop::PlayerId from, const coop::Message& message, net::Millis now) {
  CoopHostAsks& asks = state_.asks;
  if (const auto* form = std::get_if<coop::PartnerForm>(&message)) {
    // The link's player's own partner, whatever player the message names.
    setPartner(from, form->species);
  } else if (const auto* ask = std::get_if<coop::WorldAsk>(&message)) {
    // Taken after the host's next tick (share), against its own world.
    asks.world.emplace_back(from, *ask);
  } else if (const auto* claim = std::get_if<coop::ItemClaim>(&message)) {
    asks.claims.emplace_back(from, *claim);
  } else if (const auto* pile = std::get_if<coop::PileAsk>(&message)) {
    asks.piles.emplace_back(from, *pile);
  } else if (const auto* travel = std::get_if<coop::TravelAsk>(&message)) {
    asks.travels.emplace_back(from, *travel);
  } else if (const auto* state = std::get_if<coop::PlayerState>(&message)) {
    receiveGuestState(state_, from, *state, now);
  } else {
    receiveRoamMessage(state_, from, message, now);
  }
}

std::vector<coop::PlayerId> CoopHostWorld::away(std::string_view mapId) const {
  std::vector<coop::PlayerId> gone;
  for (const auto& [id, where] : state_.roaming.whereabouts) {
    if (where.away || where.mapId != mapId) {
      gone.push_back(id);
    }
  }
  return gone;
}

std::vector<coop::PlayerId> CoopHostWorld::playersOn(std::string_view mapId) const {
  std::vector<coop::PlayerId> here = state_.authority.playersOn(mapId);
  const auto& whereabouts = state_.roaming.whereabouts;
  std::erase_if(here, [&](coop::PlayerId id) {
    const auto where = whereabouts.find(id);
    return where != whereabouts.end() && where->second.mapId != mapId;
  });
  return here;
}

std::vector<CoopOutgoing> CoopHostWorld::tick(game::field::Field& field, std::uint32_t mapSerial,
                                              std::optional<std::int32_t> arrivalExit,
                                              net::Millis now) {
  const std::string& mapId = field.terrain().mapId();
  if (mapId.empty()) {
    return {};
  }
  coop::WorldAuthority& authority = state_.authority;
  authority.setWorldMap(mapId);
  authority.setHostPose(coopPoseOf(mapId, field.actors().host().state()), now);
  if (state_.bodies.mapSerial != mapSerial) {
    enterHostMap(state_, mapSerial, mapId, now);
  }
  takeOverNpcs(state_, field);
  std::vector<CoopOutgoing> out = std::exchange(state_.asks.leadBattles, {});
  takeTravels(state_, out);
  for (CoopOutgoing& moved : tickHostBodies(state_, field, arrivalExit, now)) {
    out.push_back(std::move(moved));
  }
  shareCoopRiders(state_, field);
  const auto& whereabouts = state_.roaming.whereabouts;
  for (const coop::PlayerRecord& record : authority.players()) {
    const auto where = whereabouts.find(record.id);
    authority.setFighting(record.id, std::ranges::contains(state_.battle, record.id) ||
                                         (where != whereabouts.end() && where->second.fighting));
  }
  if (authority.revision() != state_.sync.rosterSent) {
    state_.sync.rosterSent = authority.revision();
    const coop::Roster roster = authority.roster();
    for (const coop::PlayerRecord& record : authority.players()) {
      if (record.id != coop::HostPlayerId) {
        out.push_back({.to = record.id, .message = roster});
      }
    }
  }
  return out;
}

} // namespace dwe::app
