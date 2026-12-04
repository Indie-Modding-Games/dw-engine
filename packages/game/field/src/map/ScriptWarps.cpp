#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>
#include <dwe/game/field/field.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "messages.hpp"

namespace dwe::game::field {

bool Field::warpsOn(std::int32_t trigger) const {
  if (const auto exit = rules_.triggers.exitOf(trigger)) {
    const auto warp = std::ranges::find(warps_, *exit, &assets::MapWarp::exit);
    if (warp != warps_.end() && warp->targetMapId) {
      return true;
    }
  }
  return std::ranges::contains(warpingStepCells_, trigger);
}

void Field::refreshScriptWarps() {
  warpingStepCells_.clear();
  for (const ScriptWarp& warp : scriptWarps_) {
    if (warp.map != mapId_) {
      continue;
    }
    if (warp.via != WarpVia::Step || std::ranges::contains(warpingStepCells_, warp.section)) {
      continue;
    }
    const bool warps =
        explore_
            ? !explorationWarps(scriptWarps_, mapId_, WarpVia::Step, warp.section, hasMap_).empty()
            : warpOnCell(scriptWarps_, mapId_, WarpVia::Step, warp.section, facts_, unknownPolicy_)
                      .warp != nullptr;
    if (warps) {
      warpingStepCells_.push_back(warp.section);
    }
  }
}

void Field::reloadData(FieldRules rules, std::vector<ScriptWarp> scriptWarps) {
  rules_ = std::move(rules);
  scriptWarps_ = std::move(scriptWarps);
  choice_.reset();
  choiceWarps_.clear();
  choiceVanilla_ = nullptr;
  undecidedReported_.clear();
  allowedReported_.clear();
  ambiguousReported_.clear();
  follow_.setGestureWait(rules_.partner.gestureIdlePlays);
  refreshScriptWarps();
}

void Field::writeTriggersOf(const ScriptWarp& warp) {
  if (!writeTrigger_ || warp.setsFlags.empty()) {
    return;
  }
  for (const FlagEffect& effect : warp.setsFlags) {
    writeTrigger_(effect.trigger, effect.set);
  }
  refreshScriptWarps();
}

std::optional<MapChange> Field::takeScriptWarp(WarpVia via, std::int32_t value) {
  const CellWarp cell = warpOnCell(scriptWarps_, mapId_, via, value, facts_, unknownPolicy_);
  if (explore_) {
    if (auto explored = exploreScriptWarp(via, value, cell)) {
      return explored;
    }
    if (choice_) {
      return std::nullopt;
    }
  }
  if (cell.warp != nullptr && cell.warp->targetMap) {
    const auto index = static_cast<std::size_t>(cell.warp - scriptWarps_.data());
    if (!cell.decision.allowed.empty() && !std::ranges::contains(allowedReported_, index)) {
      allowedReported_.push_back(index);
      std::string allowed;
      for (const std::string& reason : cell.decision.allowed) {
        allowed += (allowed.empty() ? "" : "; ") + reason;
      }
      core::logInfo("{}", core::formatMessage(messages::ScriptWarpAllowed, mapId_, value,
                                              cell.warp->source, allowed));
    }
    if (!cell.ambiguous.empty() &&
        !std::ranges::contains(ambiguousReported_, std::pair{mapId_, value})) {
      ambiguousReported_.emplace_back(mapId_, value);
      std::string places;
      for (const ScriptWarp* warp : cell.ambiguous) {
        places += std::format("{}{} exit {}", places.empty() ? "" : ", ",
                              warp->targetMap.value_or("?"), warp->targetExit);
      }
      core::logInfo("{}", core::formatMessage(messages::ScriptWarpAmbiguous, mapId_, value, places,
                                              cell.warp->source));
    }
    MapChange change{.map = *cell.warp->targetMap,
                     .exit = cell.warp->targetExit,
                     .trigger = value,
                     .arrivalSection = cell.warp->arrivalSection};
    if (!exitOpen(change)) {
      return std::nullopt;
    }
    writeTriggersOf(*cell.warp);
    return change;
  }
  if (cell.undecided && !std::ranges::contains(undecidedReported_, std::pair{mapId_, value})) {
    undecidedReported_.emplace_back(mapId_, value);
    core::logInfo("{}", core::formatMessage(messages::ScriptWarpUndecided, mapId_, value));
  }
  return std::nullopt;
}

std::optional<MapChange> Field::exploreScriptWarp(WarpVia via, std::int32_t value,
                                                  const CellWarp& cell) {
  std::vector<const ScriptWarp*> places =
      explorationWarps(scriptWarps_, mapId_, via, value, hasMap_);
  const ScriptWarp* vanilla = cell.warp != nullptr && cell.warp->targetMap ? cell.warp : nullptr;
  // Crossing a strip back and forth after staying on it asks no more on this map.
  if (via == WarpVia::Step && std::ranges::contains(stayedStepCells_, value)) {
    return std::nullopt;
  }
  const auto samePlace = [](const ScriptWarp* left, const ScriptWarp* right) {
    return left != nullptr && right != nullptr && left->targetMap == right->targetMap &&
           left->targetExit == right->targetExit;
  };
  // Where the original goes and nowhere else: the original's way, with its logs.
  if (places.empty() || (places.size() == 1 && samePlace(places.front(), vanilla))) {
    return std::nullopt;
  }
  // A step cell the story keeps closed may lie across the way: the snowfield maps' bands warp into
  // the house only for a sick partner (script 90 section 0x33, script 203). Taken on every
  // crossing, such a band traps the player, so the player chooses there, staying included; a
  // confirm cell was asked for.
  if (places.size() == 1 && via == WarpVia::Confirm) {
    return takeExplored(*places.front(), vanilla, value);
  }
  DestinationChoice choice{.map = mapId_, .cell = value, .places = {}, .vanilla = std::nullopt};
  std::vector<const ScriptWarp*> shown;
  for (const ScriptWarp* place : places) {
    if (!place->targetMap) {
      continue; // explorationWarps gives none without a target; a place needs one to be shown
    }
    choice.places.push_back(
        MapChange{.map = *place->targetMap, .exit = place->targetExit, .trigger = value});
    if (!choice.vanilla && samePlace(place, vanilla)) {
      choice.vanilla = shown.size();
    }
    shown.push_back(place);
  }
  if (shown.empty()) {
    return std::nullopt;
  }
  core::logInfo("{}",
                core::formatMessage(messages::ExplorationChoice, mapId_, value, shown.size()));
  choice_ = std::move(choice);
  choiceWarps_ = std::move(shown);
  choiceVanilla_ = vanilla;
  return std::nullopt;
}

std::optional<MapChange> Field::takeExplored(const ScriptWarp& warp, const ScriptWarp* vanilla,
                                             std::int32_t value) {
  if (!warp.targetMap) {
    return std::nullopt;
  }
  const bool vanillaPlace = vanilla != nullptr && vanilla->targetMap == warp.targetMap &&
                            vanilla->targetExit == warp.targetExit;
  if (!vanillaPlace) {
    core::logInfo("{}", core::formatMessage(messages::ExplorationOpened, mapId_, value,
                                            *warp.targetMap, warp.targetExit, warp.source));
  }
  // The story's own place is taken by the warp the original takes, so its sets_flags and its
  // arrival section are the original's (the first warp of a place, which the chooser shows, may be
  // another path to it).
  const ScriptWarp& taken = vanillaPlace ? *vanilla : warp;
  MapChange change{.map = *warp.targetMap,
                   .exit = warp.targetExit,
                   .trigger = value,
                   .arrivalSection = taken.arrivalSection};
  if (!exitOpen(change)) {
    return std::nullopt;
  }
  writeTriggersOf(taken);
  return change;
}

void Field::setStoryCells(bool storyCells) {
  if (storyCells_ == storyCells) {
    return;
  }
  storyCells_ = storyCells;
  core::logDebug("[port:field] checkMapInteraction (tamer.c:660): map {} cells run by {}", mapId_,
                 storyCells ? "the story" : "field/script_warps");
}

void Field::setExplore(bool explore) {
  if (explore_ == explore) {
    return;
  }
  explore_ = explore;
  core::logInfo("{}",
                core::formatMessage(explore ? messages::ExplorationOn : messages::ExplorationOff));
  if (!explore) {
    choice_.reset();
    choiceWarps_.clear();
    choiceVanilla_ = nullptr;
  }
  refreshScriptWarps();
}

void Field::chooseDestination(std::optional<std::size_t> place) {
  if (!choice_ || (place && *place >= choiceWarps_.size())) {
    return;
  }
  const ScriptWarp* warp = place ? choiceWarps_[*place] : nullptr;
  const ScriptWarp* vanilla = choiceVanilla_;
  const std::int32_t value = choice_->cell;
  choice_.reset();
  choiceWarps_.clear();
  choiceVanilla_ = nullptr;
  if (warp == nullptr) {
    if (warpViaOf(value, rules_.triggers) == WarpVia::Step &&
        !std::ranges::contains(stayedStepCells_, value)) {
      stayedStepCells_.push_back(value);
      core::logInfo("{}", core::formatMessage(messages::ExplorationStayed, mapId_, value));
    }
    return;
  }
  if (auto change = takeExplored(*warp, vanilla, value)) {
    leave(std::move(*change));
  }
}

} // namespace dwe::game::field
