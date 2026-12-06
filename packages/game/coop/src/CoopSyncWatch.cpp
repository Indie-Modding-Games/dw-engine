#include <CoopAuthority.hpp>
#include <CoopSyncWatch.hpp>

#include <algorithm>
#include <format>

namespace dwe::game::coop {

SequenceWatch::Arrival SequenceWatch::observe(std::uint32_t number) {
  ++received_;
  if (!newest_) {
    newest_ = number;
    return Arrival::First;
  }
  if (number == *newest_) {
    ++repeats_;
    return Arrival::Repeat;
  }
  if (!sequenceNewer(number, *newest_)) {
    // It was counted lost when the gap opened: it only came late.
    ++late_;
    if (lost_ > 0) {
      --lost_;
    }
    return Arrival::Late;
  }
  const std::uint32_t gap = number - *newest_ - 1;
  newest_ = number;
  lost_ += gap;
  return gap == 0 ? Arrival::InOrder : Arrival::AfterGap;
}

void SyncEventLog::note(std::string text) {
  events_.push_back(std::format("{} ms, tick {}: {}", now_.count(), worldTick_, text));
}

void SyncMonitor::authority(std::vector<SyncHeld> players, std::uint32_t worldTick,
                            net::Millis now) {
  events_.at(now);
  events_.atTick(worldTick);
  for (const SyncHeld& player : players) {
    const auto known = maps_.find(player.id);
    if (known != maps_.end() && known->second != player.mapId) {
      events_.note(
          std::format("map: player {} went from {} to {}", player.id, known->second, player.mapId));
    }
    maps_[player.id] = player.mapId;
  }
  std::erase_if(maps_, [&](const auto& entry) {
    return std::ranges::none_of(players, [&](const SyncHeld& p) { return p.id == entry.first; });
  });
  authority_ = std::move(players);
  for (const auto& [guest, state] : guests_) {
    if (state.newest) {
      compare(guest);
    }
  }
}

void SyncMonitor::report(PlayerId guest, const SyncReport& report, net::Millis now) {
  events_.at(now);
  Guest& state = guests_[guest];
  if (const auto arrival = state.reports.observe(report.sequence);
      arrival == SequenceWatch::Arrival::Late || arrival == SequenceWatch::Arrival::Repeat) {
    return;
  }
  if (trace_) {
    for (const SyncHeld& held : report.players) {
      const auto truth = std::ranges::find(authority_, held.id, &SyncHeld::id);
      events_.note(std::format(
          "update: player {} report {} (snapshot tick {}) holds player {} at {}; the "
          "host has {}",
          guest, report.sequence, report.snapshotTick, held.id,
          syncPlaceText(held.mapId, held.x, held.y, held.z),
          truth == authority_.end() ? std::string{"nothing"}
                                    : syncPlaceText(truth->mapId, truth->x, truth->y, truth->z)));
    }
  }
  if (report.snapshotsLost > state.snapshotsLost) {
    events_.note(std::format("lost: player {} missed {} more snapshots ({} in all)", guest,
                             report.snapshotsLost - state.snapshotsLost, report.snapshotsLost));
  }
  if (report.snapshotsLate > state.snapshotsLate) {
    events_.note(std::format("late: player {} got {} more snapshots out of order ({} in all)",
                             guest, report.snapshotsLate - state.snapshotsLate,
                             report.snapshotsLate));
  }
  state.snapshotsLost = report.snapshotsLost;
  state.snapshotsLate = report.snapshotsLate;
  for (const SyncHeld& held : report.players) {
    const auto known = state.heldMaps.find(held.id);
    if (known != state.heldMaps.end() && known->second != held.mapId) {
      events_.note(std::format("map: player {} now holds player {} on {} (was {})", guest, held.id,
                               held.mapId, known->second));
    }
    state.heldMaps[held.id] = held.mapId;
  }
  state.newest = report;
  state.reportedAt = now;
  compare(guest);
}

void SyncMonitor::states(PlayerId guest, const SequenceWatch& watch) {
  Guest& state = guests_[guest];
  if (watch.lost() > state.statesLost) {
    events_.note(std::format("lost: the host missed {} more states of player {} ({} in all)",
                             watch.lost() - state.statesLost, guest, watch.lost()));
  }
  if (watch.late() > state.statesLate) {
    events_.note(std::format("late: the host got {} more states of player {} out of order",
                             watch.late() - state.statesLate, guest));
  }
  state.statesLost = watch.lost();
  state.statesLate = watch.late();
}

void SyncMonitor::forget(PlayerId guest) {
  guests_.erase(guest);
  divergences_.forget(guest);
}

void SyncMonitor::compare(PlayerId guest) {
  for (std::string& event :
       divergences_.judge(guest, *guests_.at(guest).newest, authority_, events_.now())) {
    events_.note(std::move(event));
  }
}

std::vector<std::string> SyncMonitor::takeEvents() {
  return events_.take();
}

std::vector<SyncDivergence> SyncMonitor::divergences() const {
  return divergences_.list();
}

bool SyncMonitor::converged(net::Millis since) const {
  if (!divergences_.empty() || authority_.empty()) {
    return false;
  }
  return std::ranges::all_of(guests_, [&](const auto& entry) {
    const Guest& guest = entry.second;
    return guest.newest && guest.reportedAt >= since &&
           guest.newest->players.size() == authority_.size();
  });
}

std::vector<std::string> SyncMonitor::lines(net::Millis now) const {
  std::vector<std::string> out;
  out.push_back(std::format("host world tick {}, {} players, {} guests reporting",
                            events_.worldTick(), authority_.size(), guests_.size()));
  for (const SyncHeld& player : authority_) {
    out.push_back(std::format("  player {}: {}", player.id,
                              syncPlaceText(player.mapId, player.x, player.y, player.z)));
  }
  for (const auto& [id, guest] : guests_) {
    if (!guest.newest) {
      out.push_back(std::format("guest {}: no report yet", id));
      continue;
    }
    const SyncReport& report = *guest.newest;
    out.push_back(std::format(
        "guest {}: report {} ms ago, snapshot tick {} ({} behind), snapshots lost {} late {}, "
        "states lost {} late {}",
        id, (now - guest.reportedAt).count(), report.snapshotTick,
        static_cast<std::int64_t>(events_.worldTick()) -
            static_cast<std::int64_t>(report.snapshotTick),
        report.snapshotsLost, report.snapshotsLate, guest.statesLost, guest.statesLate));
    for (const SyncHeld& held : report.players) {
      const SyncDivergence* open = divergences_.find(id, held.id);
      out.push_back(std::format("    holds player {}: {}{}", held.id,
                                syncPlaceText(held.mapId, held.x, held.y, held.z),
                                open == nullptr    ? std::string{""}
                                : open->persistent ? std::string{"  DIVERGED"}
                                                   : std::string{"  (off)"}));
    }
  }
  return out;
}

} // namespace dwe::game::coop
