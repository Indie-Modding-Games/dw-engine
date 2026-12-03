#include "coop/roam/CoopRoamMaps.hpp"

#include <dwe/core/log.hpp>

#include <algorithm>
#include <utility>

#include "coop/world/CoopWorld.hpp"

namespace dwe::app {

namespace coop = game::coop;

namespace {

std::vector<coop::NpcsGone> goneMessages(std::string_view mapId,
                                         const std::set<std::int16_t>& slots) {
  std::vector<coop::NpcsGone> messages;
  for (const std::int16_t slot : slots) {
    if (messages.empty() || messages.back().slots.size() >= coop::MaxGoneNpcs) {
      messages.push_back({.mapId = std::string{mapId}, .slots = {}});
    }
    messages.back().slots.push_back(slot);
  }
  return messages;
}

} // namespace

bool CoopRoamMaps::update(std::span<const Guest> guests, std::string_view hostMap,
                          net::Millis now) {
  guests_.assign(guests.begin(), guests.end());
  hostMap_ = hostMap;
  std::vector<coop::MapPresence> heard;
  std::vector<coop::MapPresence> present;
  for (const Guest& guest : guests) {
    const coop::MapPresence presence{
        .id = guest.id, .mapId = guest.mapId, .fighting = guest.fighting};
    present.push_back(presence);
    if (guest.heard) {
      heard.push_back(presence);
    }
  }
  engagements_.update(present, now);
  const bool changed = leads_.update(heard, hostMap);
  // A map nobody stands on, or the host's, forgets its NPCs gone and its lead's ground.
  const auto vacant = [&](std::string_view mapId) {
    return mapId == hostMap ||
           std::ranges::none_of(guests_, [&](const Guest& guest) { return guest.mapId == mapId; });
  };
  std::erase_if(gone_, [&](const auto& entry) { return vacant(entry.first); });
  std::erase_if(leadSeen_, [&](const auto& entry) { return now - entry.second.at > HandOverAge; });
  std::erase_if(ground_, [&](const auto& entry) {
    return vacant(entry.first) || leads_.leadOf(entry.first) != entry.second.lead;
  });
  std::erase_if(npcRelays_, [&](const auto& entry) {
    return std::ranges::none_of(guests_,
                                [&](const Guest& guest) { return guest.id == entry.first; });
  });
  return changed;
}

std::optional<CoopRoamMaps::HandOver> CoopRoamMaps::handOver(std::string_view mapId,
                                                             net::Millis now) const {
  HandOver taken;
  if (const auto seen = leadSeen_.find(mapId);
      seen != leadSeen_.end() && now - seen->second.at <= HandOverAge) {
    taken.npcs = seen->second.npcs.npcs;
  }
  if (const auto gone = gone_.find(mapId); gone != gone_.end()) {
    taken.gone.assign(gone->second.begin(), gone->second.end());
  }
  if (taken.npcs.empty() && taken.gone.empty()) {
    return std::nullopt;
  }
  return taken;
}

std::vector<coop::PlayerId> CoopRoamMaps::othersOn(std::string_view mapId,
                                                   coop::PlayerId but) const {
  std::vector<coop::PlayerId> others;
  for (const Guest& guest : guests_) {
    if (guest.id != but && guest.mapId == mapId) {
      others.push_back(guest.id);
    }
  }
  return others;
}

void CoopRoamMaps::receive(coop::PlayerId from, std::string_view fromMap,
                           const coop::Message& message, net::Millis now) {
  if (const auto* npcs = std::get_if<coop::LeadNpcs>(&message)) {
    if (npcs->lead != from || npcs->mapId != fromMap || leads_.leadOf(fromMap) != from) {
      return;
    }
    leadSeen_[std::string{fromMap}] = {.npcs = *npcs, .at = now};
    for (const coop::PlayerId other : othersOn(fromMap, from)) {
      npcRelays_[other] = *npcs;
    }
    return;
  }
  if (const auto* gone = std::get_if<coop::NpcsGone>(&message)) {
    if (gone->mapId != fromMap || fromMap.empty() || fromMap == hostMap_) {
      return;
    }
    std::set<std::int16_t>& known = gone_[std::string{fromMap}];
    coop::NpcsGone news{.mapId = gone->mapId, .slots = {}};
    for (const std::int16_t slot : gone->slots) {
      if (known.insert(slot).second) {
        news.slots.push_back(slot);
      }
    }
    if (!news.slots.empty()) {
      core::logInfo("coop: player {} took {} NPCs off {}", from, news.slots.size(), news.mapId);
      goneNews_.emplace_back(from, std::move(news));
    }
    return;
  }
  if (const auto* ground = std::get_if<coop::GroundItems>(&message)) {
    if (ground->mapId != fromMap || leads_.leadOf(fromMap) != from) {
      return;
    }
    LeadGround& kept = ground_[std::string{fromMap}];
    if (kept.lead != from || kept.list != *ground) {
      kept = {.lead = from, .list = *ground};
      groundNews_.insert(std::string{fromMap});
    }
  }
}

std::vector<CoopOutgoing> CoopRoamMaps::takeNpcRelays() {
  std::vector<CoopOutgoing> out;
  for (auto& [to, npcs] : std::exchange(npcRelays_, {})) {
    const auto guest = std::ranges::find(guests_, to, &Guest::id);
    if (guest != guests_.end() && guest->mapId == npcs.mapId) {
      out.push_back({.to = to, .message = std::move(npcs)});
    }
  }
  return out;
}

void CoopRoamMaps::sendGround(std::string_view mapId, std::vector<CoopOutgoing>& out) const {
  const coop::GroundItems* list = groundOf(mapId);
  if (list == nullptr) {
    return;
  }
  for (const coop::PlayerId other : othersOn(mapId, *leads_.leadOf(mapId))) {
    out.push_back({.to = other, .message = *list});
  }
}

void CoopRoamMaps::share(std::vector<CoopOutgoing>& out) {
  for (auto& [from, gone] : std::exchange(goneNews_, {})) {
    for (const coop::PlayerId other : othersOn(gone.mapId, from)) {
      out.push_back({.to = other, .message = gone});
    }
  }
  for (const std::string& mapId : std::exchange(groundNews_, {})) {
    sendGround(mapId, out);
  }
  // A guest that came to a host-less map: the NPCs gone there and the lead's ground.
  for (const Guest& guest : guests_) {
    std::string& arrived = arrivedOn_[guest.id];
    if (guest.mapId.empty() || arrived == guest.mapId) {
      continue;
    }
    arrived = guest.mapId;
    if (const auto gone = gone_.find(guest.mapId); gone != gone_.end()) {
      for (coop::NpcsGone& message : goneMessages(guest.mapId, gone->second)) {
        out.push_back({.to = guest.id, .message = std::move(message)});
      }
    }
    if (const coop::GroundItems* list = groundOf(guest.mapId);
        list != nullptr && leads_.leadOf(guest.mapId) != guest.id) {
      out.push_back({.to = guest.id, .message = *list});
    }
  }
}

bool CoopRoamMaps::grant(coop::PlayerId from, const coop::ItemClaim& claim,
                         std::vector<CoopOutgoing>& out) {
  const std::optional<coop::PlayerId> lead = leads_.leadOf(claim.mapId);
  const auto kept = ground_.find(claim.mapId);
  if (!lead || kept == ground_.end() || kept->second.lead != *lead) {
    return false;
  }
  std::vector<coop::GroundEntry>& items = kept->second.list.items;
  const auto item = std::ranges::find_if(items, [&](const coop::GroundEntry& entry) {
    return entry.slot == claim.key && entry.id == claim.id;
  });
  if (item == items.end()) {
    return false;
  }
  const auto slot = static_cast<std::int16_t>(item->slot);
  items.erase(item);
  if (from != *lead) {
    out.push_back(
        {.to = *lead,
         .message = coop::GroundTaken{.mapId = claim.mapId, .slot = slot, .id = claim.id}});
  }
  sendGround(claim.mapId, out);
  return true;
}

void CoopRoamMaps::leave(coop::PlayerId id) {
  engagements_.leave(id);
  npcRelays_.erase(id);
  arrivedOn_.erase(id);
  std::erase_if(guests_, [id](const Guest& guest) { return guest.id == id; });
}

const coop::GroundItems* CoopRoamMaps::groundOf(std::string_view mapId) const {
  const auto kept = ground_.find(mapId);
  if (kept == ground_.end() || leads_.leadOf(mapId) != kept->second.lead) {
    return nullptr;
  }
  return &kept->second.list;
}

} // namespace dwe::app
