#pragma once

#include <dwe/core/error.hpp>
#include <dwe/platform/events.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "control_json.hpp"
#include "story_set_command.hpp"

namespace dwe::app {

// story_run: a section of a story script run as a cell or a talk would (the map editor's play),
// or, with `code`, a story patch's text for that script whose function for the section runs once
// in its place (StoryLuaHost::stageSection), in the environment of `pack` when given.
struct StoryRun {
  std::uint16_t script = 0;
  std::uint16_t section = 0;
  std::optional<std::string> code;
  std::optional<std::string> pack;
};

struct ControlRequest {
  enum class Kind : std::uint8_t {
    Status,       // status: tick, paused, mode, map, held keys
    State,        // state {path?}: the state trace's line of now, or the part the path names
    Press,        // press {keys, ticks = 6}: the keys down for exactly that many ticks
    Hold,         // hold {keys}: the keys down until released
    Release,      // release {keys?}: those keys, or all of them, up
    Pause,        // pause {alpha?}: no logic tick runs until resume or advance; with alpha, the
                  // frames are drawn that fraction of a tick past the last (0 to 1)
    Resume,       // resume: the logic runs at its pace again
    Advance,      // advance {ticks}: that many ticks run; paused, exactly them and no more
    Screenshot,   // screenshot {path}: the next frame drawn, as a PNG
    Script,       // script {code}: a line of the game's scripts, as the console runs it
    Place,        // place {text}: place("<who> <x> <z> <rotation>") (place_command.hpp)
    Battle,       // battle {target}: battle("<target>"), such as story:2
    Load,         // load {save | scene}: a save file, or a new game on a map
    Trace,        // trace {path?}: writes the state trace to the file; without one it stops
    Quit,         // quit: the game closes
    Rescan,       // rescan: the packs' files are listed again (new files are seen)
    ReloadMap,    // reload_map {exit?}: rescan, then the current map read again and re-entered
    StoryState,   // story_state {path?}: the story's triggers, variables, script and the camera
    Overlay,      // overlay {on?}: the map's debug overlay on, off, or toggled without `on`
    Live,         // live: where the characters stand, the view and the newest warning, compactly
    PreviewMap,   // preview_map {map, patch, pack?}: the map entered again with the patch on top
    PreviewClear, // preview_clear: the preview dropped, the map as the packs give it
    LogTail,      // log_tail {since?}: the warnings and errors logged after `since`
    StorySet,     // story_set {kind, number, value}: a story trigger or variable written
    StoryRun,     // story_run {script, section, code?, pack?}: a story section run, or code for it
  };
  Kind kind = Kind::Status;
  // The keys of press, hold and release, by name (keyNamed), in the order given.
  std::vector<platform::KeyCode> keys;
  std::vector<std::string> keyNames;
  // press: how long the keys stay down; advance: how many ticks run.
  std::uint64_t ticks = 0;
  // pause: where between two ticks the paused frames are drawn; none for the clock's.
  std::optional<double> alpha;
  // state: the path; script: the line; place: its argument; battle: the target; load: the map.
  std::string text;
  // screenshot: the picture; load: the save; trace: the file, none to stop it.
  std::optional<std::filesystem::path> path;
  // reload_map: the exit to enter by; none keeps the player where they stand.
  std::optional<std::int32_t> exit;
  // overlay: on or off; none toggles it.
  std::optional<bool> on;
  // preview_map: the patch's YAML text (the map is `text`) and the pack whose rights it has.
  std::string patch;
  std::optional<std::string> pack;
  // log_tail: the newest sequence number the client has; none for every entry kept.
  std::optional<std::uint64_t> since;
  // story_set: the trigger or variable written.
  StoryWrite story;
  // story_run: the section run.
  StoryRun run;
};

// A request line read: its id, echoed by the reply even when the rest is wrong, and the request.
struct ParsedControlRequest {
  JsonValue id;
  core::Result<ControlRequest> request;
};

ParsedControlRequest parseControlRequest(std::string_view line);

} // namespace dwe::app
