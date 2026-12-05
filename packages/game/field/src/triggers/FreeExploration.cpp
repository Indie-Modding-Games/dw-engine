#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <Field.hpp>
#include <FreeExploration.hpp>

#include <algorithm>
#include <utility>

#include "messages.hpp"

namespace dwe::game::field {

namespace {

bool samePlace(const ScriptWarp* left, const ScriptWarp* right) {
  return left != nullptr && right != nullptr && left->targetMap == right->targetMap &&
         left->targetExit == right->targetExit;
}

} // namespace

void FreeExploration::setExplore(bool explore) {
  if (explore_ == explore) {
    return;
  }
  explore_ = explore;
  core::logInfo("{}",
                core::formatMessage(explore ? messages::ExplorationOn : messages::ExplorationOff));
  if (!explore) {
    forgetChoice();
  }
  field_->triggers().warps().refresh();
}

void FreeExploration::setStoryCells(bool storyCells) {
  if (storyCells_ == storyCells) {
    return;
  }
  storyCells_ = storyCells;
  core::logDebug("[port:field] checkMapInteraction (tamer.c:660): map {} cells run by {}",
                 field_->terrain().mapId(), storyCells ? "the story" : "field/script_warps");
}

std::optional<MapChange> FreeExploration::explore(WarpVia via, std::int32_t value,
                                                  const CellWarp& cell) {
  const std::vector<const ScriptWarp*> places = field_->triggers().warps().places(via, value);
  const ScriptWarp* vanilla = cell.warp != nullptr && cell.warp->targetMap ? cell.warp : nullptr;
  // Crossing a strip back and forth after staying on it asks no more on this map.
  if (via == WarpVia::Step && std::ranges::contains(stayed_, value)) {
    return std::nullopt;
  }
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
  const std::string& map = field_->terrain().mapId();
  DestinationChoice choice{.map = map, .cell = value, .places = {}, .vanilla = std::nullopt};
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
  core::logInfo("{}", core::formatMessage(messages::ExplorationChoice, map, value, shown.size()));
  choice_ = std::move(choice);
  choiceWarps_ = std::move(shown);
  choiceVanilla_ = vanilla;
  return std::nullopt;
}

std::optional<MapChange> FreeExploration::takeExplored(const ScriptWarp& warp,
                                                       const ScriptWarp* vanilla,
                                                       std::int32_t value) {
  if (!warp.targetMap) {
    return std::nullopt;
  }
  const bool vanillaPlace = samePlace(vanilla, &warp);
  if (!vanillaPlace) {
    core::logInfo("{}", core::formatMessage(messages::ExplorationOpened, field_->terrain().mapId(),
                                            value, *warp.targetMap, warp.targetExit, warp.source));
  }
  // The story's own place is taken by the warp the original takes, so its sets_flags and its
  // arrival section are the original's (the first warp of a place, which the chooser shows, may be
  // another path to it).
  const ScriptWarp& taken = vanillaPlace ? *vanilla : warp;
  MapChange change{.map = *warp.targetMap,
                   .exit = warp.targetExit,
                   .trigger = value,
                   .arrivalSection = taken.arrivalSection};
  if (!field_->triggers().exits().open(change)) {
    return std::nullopt;
  }
  field_->triggers().warps().writeTriggersOf(taken);
  return change;
}

void FreeExploration::choose(std::optional<std::size_t> place) {
  if (!choice_ || (place && *place >= choiceWarps_.size())) {
    return;
  }
  const ScriptWarp* warp = place ? choiceWarps_[*place] : nullptr;
  const ScriptWarp* vanilla = choiceVanilla_;
  const std::int32_t value = choice_->cell;
  forgetChoice();
  if (warp == nullptr) {
    if (warpViaOf(value, field_->rules().triggers) == WarpVia::Step &&
        !std::ranges::contains(stayed_, value)) {
      stayed_.push_back(value);
      core::logInfo("{}", core::formatMessage(messages::ExplorationStayed,
                                              field_->terrain().mapId(), value));
    }
    return;
  }
  if (auto change = takeExplored(*warp, vanilla, value)) {
    field_->transition().leave(std::move(*change));
  }
}

void FreeExploration::forgetChoice() {
  choice_.reset();
  choiceWarps_.clear();
  choiceVanilla_ = nullptr;
}

void FreeExploration::enter() {
  forgetChoice();
  stayed_.clear();
}

} // namespace dwe::game::field
