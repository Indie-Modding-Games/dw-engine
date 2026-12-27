// The host's free roam (#450): where each guest says it stands, the maps' leads and what the guests
// on another map than the host's get of it, and «Go to».
#include <CoreLog.hpp>

#include <algorithm>
#include <numbers>
#include <utility>

#include "coop/roam/CoopRoam.hpp"
#include "coop/world/CoopHostWorldState.hpp"

namespace dwe::app {

namespace {

namespace coop = game::coop;

// How many ticks the host takes over the NPCs of a map it came to from a lead.
constexpr std::uint32_t ArrivalTicks = 60;

std::optional<coop::PlayerCorrection> travel(CoopHostWorldState& s, coop::PlayerId from,
                                             coop::PlayerId to) {
  const coop::WorldAuthority& authority = s.authority;
  const auto& whereabouts = s.roaming.whereabouts;
  const auto where = whereabouts.find(from);
  const coop::PlayerRecord* target = authority.find(to);
  if (authority.roam() != coop::CoopRoam::Free || from == to || !coop::validGuest(from) ||
      authority.find(from) == nullptr || where == whereabouts.end() || where->second.away ||
      where->second.fighting || s.roaming.movedEpoch.contains(from) || target == nullptr ||
      !target->pose) {
    return std::nullopt;
  }
  if (!coopTravelOpen(s.roaming.groupMap, authority.roster(), to, where->second.mapId)) {
    return std::nullopt;
  }
  core::logInfo("coop: player {} goes to player {} on {}", from, to, target->pose->mapId);
  return moveGuestTo(s, from, *target->pose);
}

// Every guest's whereabouts for the maps' leads: a lead heard within the quiet keeps its map.
void electLeads(CoopHostWorldState& s, net::Millis now) {
  CoopHostRoaming& roaming = s.roaming;
  std::vector<CoopRoamMaps::Guest> guests;
  for (const auto& [id, where] : roaming.whereabouts) {
    const coop::PlayerRecord* record = s.authority.find(id);
    if (record == nullptr) {
      continue;
    }
    const auto pace = roaming.heardPace.find(id);
    const bool missed =
        pace == roaming.heardPace.end() || roaming.paces - pace->second > CoopLeadQuietPaces;
    guests.push_back({.id = id,
                      .mapId = where.mapId,
                      .fighting = where.fighting,
                      .heard = now - record->heardAt <= CoopLeadQuiet || !missed});
  }
  if (roaming.maps.update(guests, s.authority.worldMap(), now)) {
    for (const CoopRoamMaps::Guest& guest : guests) {
      if (roaming.maps.leads(guest.id)) {
        core::logInfo("coop: player {} leads {}", guest.id, guest.mapId);
      }
    }
  }
  for (const coop::PlayerRecord& record : s.authority.players()) {
    s.authority.setLead(record.id, roaming.maps.leads(record.id));
  }
}

// The newest states of the other players on guest `id`'s map, when it is not the host's.
coop::MapPlayers playersWith(const CoopHostWorldState& s, coop::PlayerId id,
                             const CoopGuestWhereabouts& where, net::Millis now) {
  coop::MapPlayers list{.mapId = where.mapId, .players = {}};
  if (where.mapId.empty() || where.mapId == s.authority.worldMap()) {
    return list;
  }
  const CoopHostRoaming& roaming = s.roaming;
  for (const auto& [other, there] : roaming.whereabouts) {
    const auto state = roaming.states.find(other);
    const coop::PlayerRecord* record = s.authority.find(other);
    if (other != id && there.mapId == where.mapId && state != roaming.states.end() &&
        state->second.mapId == where.mapId && record != nullptr &&
        now - record->heardAt <= CoopMapPlayersQuiet) {
      list.players.push_back(state->second);
    }
  }
  return list;
}

} // namespace

bool guestBodyWanted(const CoopHostWorldState& s, coop::PlayerId id, std::string_view mapId) {
  if (s.authority.roam() == coop::CoopRoam::Together) {
    return true;
  }
  const auto& whereabouts = s.roaming.whereabouts;
  const auto where = whereabouts.find(id);
  return where == whereabouts.end() || where->second.mapId == mapId;
}

void enterHostMap(CoopHostWorldState& s, std::uint32_t mapSerial, const std::string& mapId,
                  net::Millis now) {
  // A new map: the field put every guest near the host (Field::placeOtherPlayersNearHost); each
  // one is told so, with the exit the host came in by. In free roam only a reload of the same map
  // does, for the guests on it.
  CoopHostBodies& bodies = s.bodies;
  const bool reload = bodies.mapSerial && bodies.mapOfSerial == mapId;
  bodies.mapSerial = mapSerial;
  bodies.mapOfSerial = mapId;
  s.roaming.hostFiguresMap.clear();
  if (s.authority.roam() == coop::CoopRoam::Together) {
    bodies.placed.clear();
  } else if (reload) {
    std::erase_if(bodies.placed, [&](coop::PlayerId id) { return guestBodyWanted(s, id, mapId); });
  }
  bodies.arrival.reset();
  if (auto handOver = s.authority.roam() == coop::CoopRoam::Free && !reload
                          ? s.roaming.maps.handOver(mapId, now)
                          : std::nullopt) {
    core::logInfo("coop: the host takes {} over from its lead: {} NPCs where they stand, {} gone",
                  mapId, handOver->npcs.size(), handOver->gone.size());
    bodies.arrival = CoopHostArrival{.handOver = std::move(*handOver), .placed = {}, .ticks = 0};
  }
}

void takeOverNpcs(CoopHostWorldState& s, game::field::Field& field) {
  auto& arrival = s.bodies.arrival;
  if (!arrival || field.transition().mapChangePending()) {
    return;
  }
  game::field::FieldNpcs& npcs = field.npcs();
  if (arrival->ticks == 0 && !arrival->handOver.gone.empty()) {
    std::vector<std::size_t> gone(arrival->handOver.gone.begin(), arrival->handOver.gone.end());
    npcs.absences().keepOffUntilReload(gone);
  }
  for (const game::field::NpcPose& pose : npcs.mirrors().poses()) {
    const auto seen = std::ranges::find(
        arrival->handOver.npcs, static_cast<std::uint16_t>(coop::NpcNetworkBase + pose.slot),
        &coop::EntityState::networkId);
    if (seen == arrival->handOver.npcs.end() || !arrival->placed.insert(pose.slot).second) {
      continue;
    }
    if (npcs.mirrors().mirror(
            {.slot = pose.slot,
             .position = {static_cast<float>(seen->x), static_cast<float>(seen->y),
                          static_cast<float>(seen->z)},
             .yaw = static_cast<float>(seen->yaw) * (std::numbers::pi_v<float> * 2.0F) / 65536.0F,
             .motion = sceneMotionOf(seen->motion)})) {
      static_cast<void>(npcs.mirrors().releaseMirror(pose.slot));
    }
  }
  if (++arrival->ticks >= ArrivalTicks || arrival->placed.size() >= arrival->handOver.npcs.size()) {
    arrival.reset();
  }
}

void takeTravels(CoopHostWorldState& s, std::vector<CoopOutgoing>& out) {
  for (const auto& [from, ask] : std::exchange(s.asks.travels, {})) {
    if (auto correction = travel(s, from, ask.to)) {
      out.push_back({.to = from, .message = std::move(*correction)});
    } else {
      core::logInfo("coop: player {} may not go to player {} now", from, ask.to);
    }
  }
}

void receiveRoamMessage(CoopHostWorldState& s, coop::PlayerId from, const coop::Message& message,
                        net::Millis now) {
  if (const auto* gone = std::get_if<coop::NpcsGone>(&message);
      gone != nullptr && gone->mapId == s.authority.worldMap()) {
    s.asks.gone.push_back(*gone);
    return;
  }
  const bool free = s.authority.roam() == coop::CoopRoam::Free;
  if (std::holds_alternative<coop::LeadNpcs>(message) ||
      std::holds_alternative<coop::NpcsGone>(message) ||
      std::holds_alternative<coop::GroundItems>(message)) {
    // A battle's stage hides the others (away), yet its player stays on its map.
    const auto& whereabouts = s.roaming.whereabouts;
    const auto where = whereabouts.find(from);
    if (free && where != whereabouts.end() &&
        (!where->second.away || std::holds_alternative<coop::NpcsGone>(message))) {
      s.roaming.maps.receive(from, where->second.mapId, message, now);
    }
    return;
  }
  const auto* battle = std::get_if<coop::LeadBattle>(&message);
  if (battle != nullptr && free && coop::validGuest(from) && battle->peer != from &&
      s.authority.find(from) != nullptr && s.authority.find(battle->peer) != nullptr) {
    s.asks.leadBattles.push_back(
        {.to = battle->peer,
         .message = coop::LeadBattle{.peer = from, .message = battle->message}});
  }
}

std::vector<CoopOutgoing> hostMapPlayers(CoopHostWorldState& s, net::Millis now) {
  if (s.authority.roam() != coop::CoopRoam::Free) {
    return {};
  }
  ++s.roaming.paces;
  electLeads(s, now);
  std::vector<CoopOutgoing> out = s.roaming.maps.takeNpcRelays();
  for (const auto& [id, where] : s.roaming.whereabouts) {
    coop::MapPlayers list = playersWith(s, id, where, now);
    if (!list.players.empty()) {
      s.roaming.sharing.insert(id);
    } else if (s.roaming.sharing.erase(id) == 0 || where.mapId.empty()) {
      continue;
    }
    out.push_back({.to = id, .message = std::move(list)});
  }
  return out;
}

} // namespace dwe::app
