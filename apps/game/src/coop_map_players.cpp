#include "coop_map_players.hpp"

#include <algorithm>

namespace dwe::app {

namespace coop = game::coop;

namespace {

constexpr std::int64_t SenderTicksPerSecond = 60;

std::uint16_t networkIdOf(coop::PlayerId id, coop::EntityRole role) {
  return static_cast<std::uint16_t>(1 + (id * 2) + (role == coop::EntityRole::Partner ? 1 : 0));
}

} // namespace

void CoopMapPlayers::receive(std::string_view mapId, std::span<const coop::PlayerState> players,
                             net::Millis now) {
  if (mapId != mapId_) {
    players_.clear();
    mapId_ = std::string{mapId};
  }
  heardAt_ = now;
  std::erase_if(players_, [&](const auto& entry) {
    return !std::ranges::contains(players, entry.first, &coop::PlayerState::player);
  });
  for (const coop::PlayerState& state : players) {
    if (state.mapId != mapId_) {
      continue;
    }
    Shown& shown = players_[state.player];
    shown.away = state.away;
    if (state.away) {
      continue;
    }
    const net::Millis sentAt{static_cast<std::int64_t>(state.sequence) * 1000 /
                             SenderTicksPerSecond};
    (void)shown.player.push(state.sequence, sentAt,
                            {.mapId = state.mapId,
                             .x = state.x,
                             .y = state.y,
                             .z = state.z,
                             .yaw = state.yaw,
                             .motion = state.motion,
                             .teleports = state.teleports},
                            now);
    shown.action = state.action;
    shown.hasPartner = state.partner.has_value();
    if (state.partner) {
      const coop::HeldPartner& partner = *state.partner;
      (void)shown.partner.push(state.sequence, sentAt,
                               {.mapId = state.mapId,
                                .x = partner.x,
                                .y = partner.y,
                                .z = partner.z,
                                .yaw = partner.yaw,
                                .motion = partner.motion,
                                .teleports = state.teleports},
                               now);
      shown.partnerAction = partner.action;
    }
  }
}

std::optional<PresentedCoopWorld> CoopMapPlayers::present(net::Millis now) const {
  if (!heardAt_ || mapId_.empty() || now - *heardAt_ > Quiet) {
    return std::nullopt;
  }
  PresentedCoopWorld world{.mapId = mapId_};
  for (const auto& [id, shown] : players_) {
    if (shown.away) {
      continue;
    }
    const auto player = shown.player.sample(now);
    if (!player) {
      continue;
    }
    world.entities.push_back({.networkId = networkIdOf(id, coop::EntityRole::Player),
                              .owner = id,
                              .role = coop::EntityRole::Player,
                              .position = {player->x, player->y, player->z},
                              .yaw = player->yaw,
                              .motion = player->motion,
                              .action = shown.action,
                              .teleports = player->teleports});
    if (const auto partner = shown.hasPartner ? shown.partner.sample(now) : std::nullopt) {
      world.entities.push_back({.networkId = networkIdOf(id, coop::EntityRole::Partner),
                                .owner = id,
                                .role = coop::EntityRole::Partner,
                                .position = {partner->x, partner->y, partner->z},
                                .yaw = partner->yaw,
                                .motion = partner->motion,
                                .action = shown.partnerAction,
                                .teleports = partner->teleports});
    }
  }
  return world;
}

void CoopMapPlayers::reset() {
  mapId_.clear();
  players_.clear();
  heardAt_.reset();
}

} // namespace dwe::app
