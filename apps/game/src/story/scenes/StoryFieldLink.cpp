#include "story/scenes/StoryFieldLink.hpp"

#include <CoreLog.hpp>
#include <Field.hpp>
#include <MapTable.hpp>
#include <ScreenHistory.hpp>
#include <StoryAdapter.hpp>
#include <StoryLock.hpp>

#include <algorithm>
#include <string_view>
#include <utility>

#include "field/FieldFeature.hpp"
#include "play/PlayEvents.hpp"

namespace dwe::app {

namespace {

constexpr std::string_view CoopGroupMapNotice = "online.coop.group_map";

} // namespace

StoryFieldLink::StoryFieldLink(session::StoryAdapter& story, FieldFeature& scene,
                               modules::EventBus* events)
    : story_(&story), scene_(&scene), events_(events) {
  story_->field().setMapChangeTarget([this](std::int32_t map, std::int32_t exit, bool showName) {
    return playMapChange(map, exit, showName);
  });
  stage_ = std::make_unique<StoryStage>(scene);
  const game::field::FieldRules& rules = scene.field().rules();
  story_->field().attachStage(stage_.get(), {.frameSeconds = rules.transition.frameSeconds,
                                             .lookTurnPerFrame = rules.scriptMotion.lookTurnSpeed *
                                                                 rules.transition.frameSeconds});
  // The hold a script keeps on the player (script_interp.c: scriptPauseGame, tickScript).
  story_->field().setFieldHoldTarget(
      [this](bool held) { scene_->field().stage().holds().holdForScript(held); });
  scene.field().triggers().exits().setFilter([this](std::string_view from, std::string_view to) {
    return story_->lock().exitOpen(from, to) && !coopClosed(to);
  });
}

StoryFieldLink::~StoryFieldLink() {
  scene_->field().triggers().exits().setFilter({});
  story_->field().setMapChangeTarget({});
  story_->field().setFieldHoldTarget({});
  story_->field().attachStage(nullptr, {});
}

void StoryFieldLink::afterFieldTick() {
  if (const auto closed = scene_->field().triggers().exits().takeClosed()) {
    core::logInfo("[port:story-lock] stage {} keeps the exit of {} (cell {}) to {} exit {} closed",
                  story_->lock().stage(), scene_->field().terrain().mapId(), closed->trigger,
                  closed->map, closed->exit);
    lock_.coopNoticed = story_->lock().exitOpen(scene_->field().terrain().mapId(), closed->map) &&
                        coopClosed(closed->map);
    lock_.noticed = true;
  }
  // A confirm cell the story lock keeps closed is not kept for the next frame either.
  const std::vector<std::int32_t> open = openCellSections();
  std::optional<std::int32_t> confirmed = scene_->field().triggers().events().confirmSection();
  if (confirmed && !std::ranges::contains(open, *confirmed)) {
    confirmed.reset();
  }
  story_->field().runCellSections(open, confirmed);
}

std::vector<std::int32_t> StoryFieldLink::openCellSections() {
  const session::StoryLock& lock = story_->lock();
  const std::string& map = scene_->field().terrain().mapId();
  std::vector<std::int32_t> open;
  std::vector<std::int32_t> closed;
  if (lock_.stalledCell) {
    if (assets::collisionCellAt(scene_->field().actors().host().state().position) ==
        *lock_.stalledCell) {
      return open;
    }
    lock_.stalledCell.reset();
  }
  for (const std::int32_t section : scene_->field().triggers().events().cellSections()) {
    if (lock.sectionOpen(map, section)) {
      open.push_back(section);
      continue;
    }
    closed.push_back(section);
    if (!std::ranges::contains(lock_.closedSections, section)) {
      core::logInfo("[port:story-lock] stage {} keeps section {} of {} closed", lock.stage(),
                    section, map);
      lock_.noticed = true;
    }
  }
  lock_.closedSections = std::move(closed);
  return open;
}

bool StoryFieldLink::coopClosed(std::string_view to) const {
  return coopGate_ && !coopGate_(to);
}

void StoryFieldLink::publishLockNotice() {
  if (!std::exchange(lock_.noticed, false)) {
    return;
  }
  publishOn(events_,
            StoryLockNoticed{.textKey = std::exchange(lock_.coopNoticed, false)
                                            ? std::string{CoopGroupMapNotice}
                                            : std::string{story_->lock().closedMessage()}});
}

void StoryFieldLink::afterMapChange() {
  if (scene_->queries().mapSerial() != map_.serial) {
    map_.serial = scene_->queries().mapSerial();
    const assets::MapTable* table = scene_->queries().mapTable();
    const assets::MapEntry* entry =
        table != nullptr ? table->find(scene_->field().terrain().mapId()) : nullptr;
    map_.number.reset();
    lock_.closedSections.clear();
    lock_.stalledCell.reset();
    if (!story_->lock().mapOpen(scene_->field().terrain().mapId())) {
      core::logWarning("[port:story-lock] the player is on {}, beyond stage {}: they stay, and "
                       "only exits into open maps work",
                       scene_->field().terrain().mapId(), story_->lock().stage());
    }
    if (entry != nullptr && entry->originalIndex) {
      map_.number = entry->index;
      followScreen(entry->index);
      story_->field().mapEntered(entry->index, scene_->queries().mapArrival().section);
    } else {
      core::logDebug("[port:story] changeMap (map.c: changeMap): map {} has no number of the "
                     "original, so no map-head section",
                     scene_->field().terrain().mapId());
    }
  }
  scene_->field().triggers().exploration().setStoryCells(map_.number.has_value() &&
                                                         story_->field().scriptsMap(*map_.number));
  publishLockNotice();
}

// map.c: changeMap: the screen left becomes the previous one; tamer.c: checkMapInteraction keeps
// a walked warp's number as the previous exit, map.c: scriptTickChangeMap the exit left by.
void StoryFieldLink::followScreen(std::int32_t map) {
  if (map_.screens == nullptr) {
    return;
  }
  const features::field::MapArrival& arrival = scene_->queries().mapArrival();
  map_.screens->arrive({.screen = map,
                        .exit = arrival.exit,
                        .walkedWarp = scene_->field().rules().triggers.exitOf(arrival.trigger)});
}

bool StoryFieldLink::playMapChange(std::int32_t map, std::int32_t exit, bool showName) {
  const assets::MapTable* table = scene_->queries().mapTable();
  const assets::MapEntry* entry = table != nullptr ? table->findByOriginalIndex(map) : nullptr;
  if (entry == nullptr || !entry->hasFile()) {
    core::logError("[port:story] scriptTickChangeMap (map.c:5277): no map {} to change to", map);
    scene_->field().transition().releaseShade();
    return false;
  }
  if (!story_->lock().exitOpen(scene_->field().terrain().mapId(), entry->id)) {
    core::logInfo("[port:story-lock] scriptTickChangeMap (map.c:5277): stage {} keeps {} closed; "
                  "the player stays on {}",
                  story_->lock().stage(), entry->id, scene_->field().terrain().mapId());
    lock_.stalledCell = assets::collisionCellAt(scene_->field().actors().host().state().position);
    lock_.noticed = true;
    // A fled battle's way back held the screen black for this change: it comes back.
    scene_->field().transition().releaseShade();
    return false;
  }
  if (coopClosed(entry->id)) {
    core::logInfo("coop: {} is a group map the host is not on; the guest stays on {}", entry->id,
                  scene_->field().terrain().mapId());
    lock_.stalledCell = assets::collisionCellAt(scene_->field().actors().host().state().position);
    lock_.coopNoticed = true;
    lock_.noticed = true;
    scene_->field().transition().releaseShade();
    return false;
  }
  scene_->field().transition().startScriptedMapChange(
      {.map = entry->id, .exit = exit, .trigger = 0}, showName);
  return true;
}

} // namespace dwe::app
