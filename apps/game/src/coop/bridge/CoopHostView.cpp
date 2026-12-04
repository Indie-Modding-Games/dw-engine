#include "coop/bridge/CoopHostView.hpp"

#include <algorithm>
#include <variant>

namespace dwe::app {

void CoopHostView::polled(net::Millis now) {
  if (!firstPolled_) {
    firstPolled_ = now;
  }
}

bool CoopHostView::receive(const game::coop::Message& message, net::Millis now) {
  if (const auto* snapshot = std::get_if<game::coop::Snapshot>(&message)) {
    (void)snapshotWatch_.observe(snapshot->worldTick);
    lastSnapshot_ = now;
    (void)snapshots_.push(*snapshot, now);
  } else if (const auto* players = std::get_if<game::coop::MapPlayers>(&message)) {
    mapPlayers_.receive(players->mapId, players->players, now);
  } else if (const auto* npcs = std::get_if<game::coop::LeadNpcs>(&message)) {
    receiveLeadNpcs(*npcs, now);
  } else {
    return false;
  }
  return true;
}

void CoopHostView::receiveLeadNpcs(const game::coop::LeadNpcs& npcs, net::Millis now) {
  if (lead_.lead != npcs.lead) {
    lead_.lead = npcs.lead;
    lead_.npcs.reset();
  }
  lead_.heard = now;
  (void)lead_.npcs.push({.mapId = npcs.mapId,
                         .worldTick = npcs.tick,
                         .acknowledgedCommand = 0,
                         .entities = npcs.npcs,
                         .npcsWhole = npcs.npcsWhole},
                        now);
}

std::optional<PresentedCoopWorld> CoopHostView::presentedLeadNpcs(net::Millis now) const {
  if (!lead_.heard || now - *lead_.heard > LeadQuiet) {
    return std::nullopt;
  }
  return lead_.npcs.sample(now);
}

net::Millis CoopHostView::worldQuietFor(net::Millis now) const {
  const std::optional<net::Millis> since = lastSnapshot_ ? lastSnapshot_ : firstPolled_;
  return since ? std::max(net::Millis{0}, now - *since) : net::Millis{0};
}

} // namespace dwe::app
