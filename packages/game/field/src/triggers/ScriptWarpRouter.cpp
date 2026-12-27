#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <Field.hpp>
#include <ScriptWarpRouter.hpp>

#include <algorithm>
#include <format>
#include <utility>

#include "messages.hpp"

namespace dwe::game::field {

ScriptWarpRouter::ScriptWarpRouter(Field& field, ScriptWarpSetup setup)
    : field_(&field), warps_(std::move(setup.warps)), facts_(std::move(setup.facts)),
      writeTrigger_(std::move(setup.writeTrigger)), unknownPolicy_(setup.unknownPolicy),
      hasMap_(std::move(setup.hasMap)) {}

void ScriptWarpRouter::refresh() {
  const std::string& map = field_->terrain().mapId();
  const bool explore = field_->triggers().exploration().explores();
  stepExits_.clear();
  for (const ScriptWarp& warp : warps_) {
    if (warp.map != map || warp.via != WarpVia::Step ||
        std::ranges::contains(stepExits_, warp.section)) {
      continue;
    }
    const bool warps =
        explore
            ? !places(WarpVia::Step, warp.section).empty()
            : warpOnCell(warps_, map, WarpVia::Step, warp.section, facts_, unknownPolicy_).warp !=
                  nullptr;
    if (warps) {
      stepExits_.push_back(warp.section);
    }
  }
}

std::optional<std::string> ScriptWarpRouter::stepTarget(std::int32_t value) const {
  if (field_->triggers().exploration().explores()) {
    const std::vector<const ScriptWarp*> found = places(WarpVia::Step, value);
    return found.empty() ? std::nullopt : found.front()->targetMap;
  }
  const ScriptWarp* warp =
      warpOnCell(warps_, field_->terrain().mapId(), WarpVia::Step, value, facts_, unknownPolicy_)
          .warp;
  return warp == nullptr ? std::nullopt : warp->targetMap;
}

void ScriptWarpRouter::reload(std::vector<ScriptWarp> warps) {
  warps_ = std::move(warps);
  reports_ = {};
}

std::vector<const ScriptWarp*> ScriptWarpRouter::places(WarpVia via, std::int32_t value) const {
  return explorationWarps(warps_, field_->terrain().mapId(), via, value, hasMap_);
}

void ScriptWarpRouter::writeTriggersOf(const ScriptWarp& warp) {
  if (!writeTrigger_ || warp.setsFlags.empty()) {
    return;
  }
  for (const FlagEffect& effect : warp.setsFlags) {
    writeTrigger_(effect.trigger, effect.set);
  }
  refresh();
}

std::optional<MapChange> ScriptWarpRouter::take(WarpVia via, std::int32_t value) {
  const CellWarp cell =
      warpOnCell(warps_, field_->terrain().mapId(), via, value, facts_, unknownPolicy_);
  FreeExploration& exploration = field_->triggers().exploration();
  if (exploration.explores()) {
    if (auto explored = exploration.explore(via, value, cell)) {
      return explored;
    }
    if (exploration.choice()) {
      return std::nullopt;
    }
  }
  report(cell, value);
  if (cell.warp == nullptr || !cell.warp->targetMap) {
    return std::nullopt;
  }
  MapChange change{.map = *cell.warp->targetMap,
                   .exit = cell.warp->targetExit,
                   .trigger = value,
                   .arrivalSection = cell.warp->arrivalSection};
  if (!field_->triggers().exits().open(change)) {
    return std::nullopt;
  }
  writeTriggersOf(*cell.warp);
  return change;
}

void ScriptWarpRouter::report(const CellWarp& cell, std::int32_t value) {
  const std::string& map = field_->terrain().mapId();
  const std::pair place{map, value};
  if (cell.warp == nullptr || !cell.warp->targetMap) {
    if (cell.undecided && !std::ranges::contains(reports_.undecided, place)) {
      reports_.undecided.push_back(place);
      core::logInfo("{}", core::formatMessage(messages::ScriptWarpUndecided, map, value));
    }
    return;
  }
  const auto index = static_cast<std::size_t>(cell.warp - warps_.data());
  if (!cell.decision.allowed.empty() && !std::ranges::contains(reports_.allowed, index)) {
    reports_.allowed.push_back(index);
    std::string allowed;
    for (const std::string& reason : cell.decision.allowed) {
      allowed += (allowed.empty() ? "" : "; ") + reason;
    }
    core::logInfo("{}", core::formatMessage(messages::ScriptWarpAllowed, map, value,
                                            cell.warp->source, allowed));
  }
  if (!cell.ambiguous.empty() && !std::ranges::contains(reports_.ambiguous, place)) {
    reports_.ambiguous.push_back(place);
    std::string places;
    for (const ScriptWarp* warp : cell.ambiguous) {
      places += std::format("{}{} exit {}", places.empty() ? "" : ", ",
                            warp->targetMap.value_or("?"), warp->targetExit);
    }
    core::logInfo("{}", core::formatMessage(messages::ScriptWarpAmbiguous, map, value, places,
                                            cell.warp->source));
  }
}

} // namespace dwe::game::field
