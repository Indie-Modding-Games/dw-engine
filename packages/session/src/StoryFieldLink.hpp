#pragma once

#include <CoreError.hpp>
#include <ScriptMotion.hpp>
#include <SessionStoryFlow.hpp>
#include <SessionStoryStageLink.hpp>
#include <StoryRunner.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace dwe::session {

class StoryScripts;

// The cell sections the story asks for at a frame of the original (tamer.c: checkMapInteraction,
// once a frame). The field ticks several times a frame and reads a confirm press on whichever tick
// it lands: a confirm cell asks only on that tick, so it is kept for the next frame, as the
// original reads the press at its next frame. A step cell asks every tick the player stands on
// it, so only the frame's own tick counts.
class FrameCells {
public:
  // The sections to ask for after a field tick: none between frames; at a frame, the tick's own
  // and a confirm cell pressed since the last frame.
  [[nodiscard]] std::vector<std::int32_t> take(std::span<const std::int32_t> sections,
                                               std::optional<std::int32_t> confirmed, bool frame);
  // Forgets a pressed confirm cell (a new map).
  void clear() { confirmed_.reset(); }

private:
  std::optional<std::int32_t> confirmed_;
};

// The cell sections asked of the runner, frame by frame (FrameCells); a step cell asks every
// frame, so only an accepted one the last frame did not ask is logged.
class StoryCellRequests {
public:
  void run(game::story::StoryRunner& runner, std::span<const std::int32_t> sections,
           std::optional<std::int32_t> confirmed);
  // A new map: a pressed confirm cell is forgotten.
  void clear() { frame_.clear(); }

private:
  FrameCells frame_;
  std::vector<std::int32_t> asked_;
};

// Where the story meets the field: its map changes, its hold on the player, the characters and the
// camera its scripted moves drive, and the map's sections a map entry or a cell asks for.
class StoryFieldLink {
public:
  // The scripts must outlive the link.
  explicit StoryFieldLink(StoryScripts& scripts) : scripts_{&scripts} {}

  // Builds the map changes, the hold and the moves, and publishes the flow orders.
  core::Result<void> wire();
  // Publishes the moves' orders, once the runner is there; each tells `named` the characters it
  // names before it runs.
  core::Result<void> publishMotion(std::function<void(std::int64_t character)> named);
  // The hold on the player, the map changes and the scripted moves (StoryFlowPorts); the state's
  // port comes from the scripts.
  [[nodiscard]] game::story::StoryFlowPorts ports();
  // Where the story's map changes play (story_flow.hpp); an empty target drops them, and the story
  // goes on as if the player stayed.
  void setMapChangeTarget(StoryMapChangeTarget target);
  // Where the story's hold on the player goes while a script runs frozen (story_flow.hpp); an
  // empty target holds nothing.
  void setFieldHoldTarget(StoryHoldTarget target);
  // The characters and the camera the scripted moves drive, and their rules from the field rules
  // (story_stage_link.hpp); null detaches it. The stage must outlive its attachment.
  void attachStage(game::story::ScriptActorsPort* stage, const game::story::MotionRules& rules);
  // The partner's sync wait_for_entity waits on (partner.c: getScriptSyncBit): the partner scenes'
  // owner lowers it when a scene starts and raises it when it is over. Until the first call, the
  // waits find it raised.
  void setPartnerSync(bool raised);
  // The player is on the map with this number of the original (walked there, loaded a save or ended
  // a script's map change): the map-head section runs at once (StoryRunner::enterMap). A script's
  // warp_to the field took (game::field::MapChange::arrivalSection) runs its arrival section
  // after it, as the script's own change would (StoryRunner::arriveWith).
  void mapEntered(std::int32_t map, std::optional<std::int32_t> arrivalSection = std::nullopt);
  // Asks for the sections of the map's script that the player's cell asked for in the last field
  // tick (game::field::Field::cellSections), at the next frame; a running script drops them. Only
  // the tick before a frame of the original asks, as the original checks the cell once a frame;
  // a confirm cell pressed between frames (game::field::Field::confirmSection) waits for it
  // (FrameCells).
  void runCellSections(std::span<const std::int32_t> sections,
                       std::optional<std::int32_t> confirmed = std::nullopt);
  // Whether the story set up the script of the map with this number (StoryRunner::scriptsMap).
  [[nodiscard]] bool scriptsMap(std::int32_t map) const;
  // A map change the field could not play ends on the map the player is on.
  void playUnplayedChange();
  // The story's scripted moves, for the moves its other orders start (start_battle's pan back onto
  // the player); null before the rules are read.
  template <class Self>
  [[nodiscard]] auto* motion(this Self& self) {
    return self.motion_ ? &*self.motion_ : nullptr;
  }

private:
  StoryScripts* scripts_;
  std::unique_ptr<StoryMapChanges> mapChanges_;
  std::unique_ptr<StoryFieldControl> fieldControl_;
  std::unique_ptr<StoryActorsLink> actors_;
  // In place, so the runner's frame systems and the move orders keep pointing at it.
  std::optional<game::story::ScriptMotion> motion_;
  std::optional<std::int32_t> enteredMap_;
  StoryCellRequests cells_;
};

} // namespace dwe::session
