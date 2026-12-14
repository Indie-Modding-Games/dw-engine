#include <CoopPlayerRegistry.hpp>

#include <algorithm>
#include <utility>

namespace dwe::game::coop {

PlayerPose poseOf(const PlayerState& state) {
  return {.mapId = state.mapId,
          .x = state.x,
          .y = state.y,
          .z = state.z,
          .yaw = state.yaw,
          .motion = state.motion,
          .teleports = state.teleports};
}

namespace {

std::string clipped(std::string text) {
  if (text.size() > MaxRosterText) {
    text.resize(MaxRosterText);
  }
  return text;
}

} // namespace

PlayerRegistry::PlayerRegistry(std::string hostName, std::string hostPartner) {
  PlayerRecord host;
  host.id = HostPlayerId;
  host.name = clipped(std::move(hostName));
  host.partnerSpecies = clipped(std::move(hostPartner));
  players_.push_back(std::move(host));
}

std::optional<PlayerId> PlayerRegistry::join(std::string name, std::string partnerSpecies,
                                             net::Millis now, std::optional<PlayerId> as) {
  if (as && (!validGuest(*as) || find(*as) != nullptr)) {
    return std::nullopt;
  }
  for (PlayerId id = as.value_or(GuestPlayerId); validPlayer(id); ++id) {
    if (find(id) != nullptr) {
      continue;
    }
    PlayerRecord guest;
    guest.id = id;
    guest.name = clipped(std::move(name));
    guest.partnerSpecies = clipped(std::move(partnerSpecies));
    guest.heardAt = now;
    guest.acceptedAt = now;
    players_.push_back(std::move(guest));
    std::ranges::sort(players_, {}, &PlayerRecord::id);
    ++revision_;
    return id;
  }
  return std::nullopt;
}

bool PlayerRegistry::leave(PlayerId id) {
  if (id == HostPlayerId) {
    return false;
  }
  const auto removed = std::erase_if(players_, [id](const PlayerRecord& r) { return r.id == id; });
  if (removed > 0) {
    ++revision_;
  }
  return removed > 0;
}

void PlayerRegistry::setPartner(PlayerId id, std::string partnerSpecies) {
  PlayerRecord* player = record(id);
  partnerSpecies = clipped(std::move(partnerSpecies));
  if (player != nullptr && player->partnerSpecies != partnerSpecies) {
    player->partnerSpecies = std::move(partnerSpecies);
    ++revision_;
  }
}

void PlayerRegistry::rename(PlayerId id, std::string name) {
  PlayerRecord* player = record(id);
  name = clipped(std::move(name));
  if (player != nullptr && !name.empty() && player->name != name) {
    player->name = std::move(name);
    ++revision_;
  }
}

void PlayerRegistry::setFighting(PlayerId id, bool fighting) {
  PlayerRecord* player = record(id);
  if (player != nullptr && player->fighting != fighting) {
    player->fighting = fighting;
    ++revision_;
  }
}

void PlayerRegistry::setLead(PlayerId id, bool lead) {
  PlayerRecord* player = record(id);
  if (player != nullptr && player->lead != lead) {
    player->lead = lead;
    ++revision_;
  }
}

const PlayerRecord* PlayerRegistry::find(PlayerId id) const {
  const auto found = std::ranges::find(players_, id, &PlayerRecord::id);
  return found != players_.end() ? &*found : nullptr;
}

PlayerRecord* PlayerRegistry::record(PlayerId id) {
  const auto found = std::ranges::find(players_, id, &PlayerRecord::id);
  return found != players_.end() ? &*found : nullptr;
}

Roster PlayerRegistry::roster() const {
  Roster roster{.revision = revision_, .players = {}};
  for (const PlayerRecord& player : players_) {
    roster.players.push_back({.id = player.id,
                              .name = player.name,
                              .partnerSpecies = player.partnerSpecies,
                              .mapId = player.pose ? player.pose->mapId : std::string{},
                              .fighting = player.fighting,
                              .lead = player.lead});
  }
  return roster;
}

std::vector<PlayerId> PlayerRegistry::playersOn(std::string_view mapId) const {
  std::vector<PlayerId> present;
  for (const PlayerRecord& player : players_) {
    if (player.pose && player.pose->mapId == mapId) {
      present.push_back(player.id);
    }
  }
  return present;
}

std::vector<PlayerId> PlayerRegistry::silent(net::Millis now, net::Millis limit) const {
  std::vector<PlayerId> quiet;
  for (const PlayerRecord& player : players_) {
    if (player.id != HostPlayerId && now - player.heardAt >= limit) {
      quiet.push_back(player.id);
    }
  }
  return quiet;
}

void PlayerRegistry::heard(PlayerId id, net::Millis now) {
  if (PlayerRecord* player = record(id)) {
    player->heardAt = now;
  }
}

} // namespace dwe::game::coop
