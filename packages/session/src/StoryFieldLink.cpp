#include <CoreLog.hpp>
#include <SessionMessages.hpp>
#include <StoryFieldLink.hpp>
#include <StoryScripts.hpp>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace dwe::session {
namespace {

// Runs a map's head section between the music's enterMap and mapHeadDone.
void runMapHead(game::story::StoryRunner& runner, game::story::MusicPort& music, std::int32_t map) {
  music.enterMap();
  runner.enterMap(map);
  music.mapHeadDone();
}

} // namespace

std::vector<std::int32_t> FrameCells::take(std::span<const std::int32_t> sections,
                                           std::optional<std::int32_t> confirmed, bool frame) {
  if (confirmed) {
    confirmed_ = confirmed;
  }
  if (!frame) {
    return {};
  }
  std::vector<std::int32_t> asked{sections.begin(), sections.end()};
  if (confirmed_ && !std::ranges::contains(asked, *confirmed_)) {
    asked.push_back(*confirmed_);
  }
  confirmed_.reset();
  return asked;
}

void StoryCellRequests::run(game::story::StoryRunner& runner,
                            std::span<const std::int32_t> sections,
                            std::optional<std::int32_t> confirmed) {
  // tamer.c: tamerTickWalkingState calls checkMapInteraction once a frame, and tickScript runs the
  // section it asked for in that same frame: a section that ends at once has ended before the next
  // frame's menu check (IS_SCRIPT_PAUSED is 1 again), so Triangle opens the menu on the cell. The
  // field ticks several times a frame here; asking only on the tick the frame runs keeps the
  // request from waiting between frames, where it shut the menu (and the talk) on the cell. A
  // confirm press read between frames waits for the frame (FrameCells), or it would be lost.
  const bool frame = runner.frameRunsNextTick();
  const std::vector<std::int32_t> frameSections = frame_.take(sections, confirmed, frame);
  if (!frame) {
    return;
  }
  std::vector<std::int32_t> asked;
  for (const std::int32_t section : frameSections) {
    if (!std::in_range<std::uint16_t>(section)) {
      core::logError("[port:story] checkMapInteraction (tamer.c:660): cell {} is no section",
                     section);
      continue;
    }
    const auto outcome = runner.requestMapSection(static_cast<std::uint16_t>(section),
                                                  game::story::StartTiming::NextFrame,
                                                  game::story::SectionSource::Cell);
    if (outcome == game::story::RequestOutcome::Accepted) {
      if (!std::ranges::contains(asked_, section)) {
        core::logDebug("[port:story] checkMapInteraction (tamer.c:660): cell section {}", section);
      }
      asked.push_back(section);
    }
  }
  asked_ = std::move(asked);
}

core::Result<void> StoryFieldLink::wire() {
  mapChanges_ = std::make_unique<StoryMapChanges>();
  fieldControl_ = std::make_unique<StoryFieldControl>();
  actors_ = std::make_unique<StoryActorsLink>();
  motion_.emplace(*actors_, game::story::MotionRules{});
  StoryScripts* scripts = scripts_;
  if (auto published = scripts->host()->publishFlowApi(*scripts->orders(),
                                                       [scripts] { return scripts->runner(); });
      !published) {
    return core::fail(messages::formatMessage(messages::StoryApiFailed, published.error().message));
  }
  return {};
}

core::Result<void>
StoryFieldLink::publishMotion(std::function<void(std::int64_t character)> named) {
  game::story::StoryRunner* runner = scripts_->runner();
  if (runner == nullptr || !motion_) {
    return {};
  }
  return scripts_->host()->publishMotionApi(*runner, *motion_, std::move(named));
}

// The hold on the player (to the field the app sets, setFieldHoldTarget), the map changes and the
// scripted moves (StoryFlowPorts). The story's state comes from StoryScripts::startRunner, which
// knows its port.
game::story::StoryFlowPorts StoryFieldLink::ports() {
  return {.state = nullptr,
          .control = fieldControl_.get(),
          .mapChange = mapChanges_.get(),
          .frameSystems = motion_ ? std::vector<game::story::ScriptFrameSystem*>{&*motion_}
                                  : std::vector<game::story::ScriptFrameSystem*>{}};
}

void StoryFieldLink::setMapChangeTarget(StoryMapChangeTarget target) {
  if (mapChanges_ != nullptr) {
    mapChanges_->setTarget(std::move(target));
  }
}

void StoryFieldLink::setFieldHoldTarget(StoryHoldTarget target) {
  if (fieldControl_ != nullptr) {
    fieldControl_->setTarget(std::move(target));
  }
}

// The scripted moves' rules come with the stage, from the field rules: until then the moves have
// none, which no order reaches since no character is on the map.
void StoryFieldLink::attachStage(game::story::ScriptActorsPort* stage,
                                 const game::story::MotionRules& rules) {
  if (actors_ == nullptr || !motion_.has_value()) {
    return;
  }
  actors_->setTarget(stage);
  if (stage != nullptr) {
    // In place, so the runner and the move orders keep pointing at it; a stage comes with a game's
    // field, before any script of it runs.
    motion_.emplace(*actors_, rules);
  }
}

void StoryFieldLink::setPartnerSync(bool raised) {
  if (!motion_.has_value()) {
    return;
  }
  motion_->waits().connectPartnerSync();
  motion_->waits().setPartnerSync(raised);
}

void StoryFieldLink::mapEntered(std::int32_t map, std::optional<std::int32_t> arrivalSection) {
  enteredMap_ = map;
  cells_.clear();
  game::story::StoryRunner* runner = scripts_->runner();
  if (runner == nullptr) {
    return;
  }
  core::logDebug("[port:story] changeMap (map.c: changeMap): map {} entered", map);
  if (arrivalSection) {
    if (std::in_range<std::uint16_t>(*arrivalSection)) {
      runner->arriveWith(static_cast<std::uint16_t>(*arrivalSection));
    } else {
      core::logError("[port:story] warp_to (script_interp.c:1402): arrival {} is no section",
                     *arrivalSection);
    }
  }
  runMapHead(*runner, scripts_->ports().music, map);
}

void StoryFieldLink::playUnplayedChange() {
  if (mapChanges_ == nullptr || !mapChanges_->takeUnplayed() || !enteredMap_) {
    return;
  }
  game::story::StoryRunner* runner = scripts_->runner();
  if (runner == nullptr) {
    return;
  }
  // The change the field could not play ends on the map the player is on, without the arrival
  // section meant for the other map.
  runner->dropMapChangeArrival();
  runMapHead(*runner, scripts_->ports().music, *enteredMap_);
}

void StoryFieldLink::runCellSections(std::span<const std::int32_t> sections,
                                     std::optional<std::int32_t> confirmed) {
  if (game::story::StoryRunner* runner = scripts_->runner()) {
    cells_.run(*runner, sections, confirmed);
  }
}

bool StoryFieldLink::scriptsMap(std::int32_t map) const {
  const game::story::StoryRunner* runner = scripts_->runner();
  return runner != nullptr && runner->map().scriptsMap(map);
}

} // namespace dwe::session
