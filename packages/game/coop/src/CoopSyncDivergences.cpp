#include <CoopSyncDivergences.hpp>

#include <algorithm>
#include <cmath>
#include <format>

namespace dwe::game::coop {

namespace {

float distanceOf(const SyncHeld& a, const SyncHeld& b) {
  const auto dx = static_cast<float>(a.x - b.x);
  const auto dy = static_cast<float>(a.y - b.y);
  const auto dz = static_cast<float>(a.z - b.z);
  return std::sqrt((dx * dx) + (dy * dy) + (dz * dz));
}

// Where `held` stands against the host's place of that player: none when it is there.
std::optional<SyncDivergence> divergenceOf(PlayerId guest, const SyncHeld& held,
                                           std::span<const SyncHeld> authority, float tolerance,
                                           net::Millis now) {
  SyncDivergence found{.guest = guest,
                       .player = held.id,
                       .heldMap = held.mapId,
                       .authorityMap = {},
                       .distance = -1.0F,
                       .since = now,
                       .persistent = false};
  const auto truth = std::ranges::find(authority, held.id, &SyncHeld::id);
  if (truth == authority.end())
    return found;
  found.authorityMap = truth->mapId;
  if (truth->mapId != held.mapId)
    return found;
  found.distance = distanceOf(*truth, held);
  if (found.distance > tolerance)
    return found;
  return std::nullopt;
}

} // namespace

std::string syncPlaceText(const std::string& mapId, std::int32_t x, std::int32_t y,
                          std::int32_t z) {
  return std::format("{} ({}, {}, {})", mapId.empty() ? std::string{"-"} : mapId, x, y, z);
}

std::vector<std::string> SyncDivergences::judge(PlayerId guest, const SyncReport& report,
                                                std::span<const SyncHeld> authority,
                                                net::Millis now) {
  std::vector<std::string> events;
  for (const SyncHeld& held : report.players) {
    settle({guest, held.id}, divergenceOf(guest, held, authority, rules_.tolerance, now), held, now,
           events);
  }
  // A player the guest no longer holds is no longer diverging there.
  std::erase_if(open_, [&](const auto& entry) {
    return entry.first.first == guest &&
           std::ranges::none_of(
               report.players, [&](const SyncHeld& held) { return held.id == entry.first.second; });
  });
  return events;
}

void SyncDivergences::settle(const Key& key, std::optional<SyncDivergence> found,
                             const SyncHeld& held, net::Millis now,
                             std::vector<std::string>& events) {
  const auto open = open_.find(key);
  if (!found) {
    if (open != open_.end() && open->second.persistent) {
      events.push_back(std::format("in sync: player {} holds player {} where the host has it again",
                                   key.first, held.id));
    }
    if (open != open_.end())
      open_.erase(open);
    return;
  }
  if (open != open_.end()) {
    found->since = open->second.since;
    found->persistent = open->second.persistent;
  }
  if (!found->persistent && now - found->since >= rules_.persistAfter) {
    found->persistent = true;
    events.push_back(std::format(
        "diverged: player {} holds player {} at {} for {} ms; the host has it on {}{}", key.first,
        held.id, syncPlaceText(held.mapId, held.x, held.y, held.z), (now - found->since).count(),
        found->authorityMap.empty() ? std::string{"nothing (gone)"} : found->authorityMap,
        found->distance >= 0.0F ? std::format(", {:.0f} units away", found->distance)
                                : std::string{}));
  }
  open_[key] = *found;
}

void SyncDivergences::forget(PlayerId guest) {
  std::erase_if(open_, [&](const auto& entry) { return entry.first.first == guest; });
}

std::vector<SyncDivergence> SyncDivergences::list() const {
  std::vector<SyncDivergence> out;
  for (const auto& [key, divergence] : open_) {
    out.push_back(divergence);
  }
  return out;
}

const SyncDivergence* SyncDivergences::find(PlayerId guest, PlayerId player) const {
  const auto open = open_.find({guest, player});
  return open == open_.end() ? nullptr : &open->second;
}

} // namespace dwe::game::coop
