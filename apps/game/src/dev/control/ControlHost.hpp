#pragma once

#include <dwe/core/error.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ControlRequest.hpp"

namespace dwe::app {

// Where the game is, for status: title, movie, interview (the new game's questions), field or
// battle, and the map of the game being played.
struct ControlStatus {
  std::string mode;
  std::string map;
  // For soak runs: the bindless table's slots in use and the GPU memory the allocator holds, when
  // the game has a renderer.
  std::optional<std::uint32_t> textures;
  std::optional<std::uint64_t> gpuBytes;
  // Whether the map debug overlay is on, when the game has one (for an editor that mirrors it).
  std::optional<bool> overlay;
  // The control channel's clients connected now, when the game counts them.
  std::optional<std::size_t> clients;
  // The map a preview_map patch is shown on; none without a preview.
  std::optional<std::string> preview;
};

// Where a character stands, in world space (apps/docs/architecture/world-space.md), and its yaw in
// radians: it faces (sin yaw, 0, cos yaw), world +Z at yaw 0.
struct ControlPose {
  float x = 0.0F;
  float y = 0.0F;
  float z = 0.0F;
  float yaw = 0.0F;
};

struct ControlNpcPose {
  // The NPC's id in the map's script.
  std::int32_t id = 0;
  ControlPose pose;
};

// The background pixels the window shows: the top-left one and the size.
struct ControlView {
  float x = 0.0F;
  float y = 0.0F;
  float width = 0.0F;
  float height = 0.0F;
};

// What live answers, beside the tick and the pause the dispatcher knows.
struct ControlLive {
  std::string mode;
  std::string map;
  // A story script or section runs (or is about to).
  bool busy = false;
  std::optional<std::string> preview;
  // The sequence number of the newest warning or error log_tail keeps; 0 for none yet.
  std::uint64_t log = 0;
  // None without a game; kept during a battle (it is fought on the field).
  std::optional<ControlPose> player;
  std::optional<ControlPose> partner;
  std::vector<ControlNpcPose> npcs;
  // The other players of a co-op game where this game draws them, by player id (in `id`).
  std::vector<ControlNpcPose> players;
  // None while no map camera is up.
  std::optional<ControlView> view;
};

// What preview_map did: the collision swapped in place, or the map entered again.
struct ControlPreview {
  std::string map;
  bool reentered = false;
};

// What preview_clear did: the map the preview was dropped from (empty without a game), and
// whether there was a preview to drop.
struct ControlPreviewCleared {
  std::string map;
  bool cleared = false;
};

// A warning or an error the log wrote, numbered from 1 in the order written.
struct ControlLogEntry {
  std::uint64_t seq = 0;
  bool error = false;
  std::string text;
};

struct ControlLogTail {
  // The newest sequence number written; 0 for none yet.
  std::uint64_t next = 0;
  std::vector<ControlLogEntry> entries;
};

// Called once a screenshot was written (its path) or could not be.
using ControlShotDone = std::function<void(core::Result<std::string>)>;

// What reload_map did: the map entered again and the exit it was entered by, none when the player
// kept their place.
struct ControlReload {
  std::string map;
  std::optional<std::int32_t> exit;
};

// What the dispatcher asks of the game. The game builds it from its own parts; the tests fake it.
struct ControlHost {
  std::function<ControlStatus()> status;
  // The state trace's line of the tick that ran last; nothing when no game is being played.
  std::function<std::optional<std::string>()> state;
  std::function<core::Result<void>(std::string_view)> runScript;
  // Loads request.path (a save) or starts a new game on request.text (a map).
  std::function<core::Result<void>(const ControlRequest&)> load;
  std::function<void(const std::filesystem::path&, ControlShotDone)> screenshot;
  std::function<core::Result<void>(const std::optional<std::filesystem::path>&)> trace;
  std::function<void()> quit;
  // The map editor's commands. A host without one answers that the game cannot do it.
  std::function<core::Result<void>()> rescan;
  std::function<core::Result<ControlReload>(std::optional<std::int32_t> exit)> reloadMap;
  // The story's state as a JSON object (story_state_json.hpp).
  std::function<core::Result<std::string>()> storyState;
  // Turns the overlay on or off (none toggles it) and says whether it is on now.
  std::function<bool(std::optional<bool> on)> overlay;
  std::function<ControlLive()> live;
  // preview_map's request (map in text, patch, pack) applied, or why not.
  std::function<core::Result<ControlPreview>(const ControlRequest&)> previewMap;
  std::function<core::Result<ControlPreviewCleared>()> previewClear;
  // The warnings and errors kept, those after `since` (all without it).
  std::function<ControlLogTail(std::optional<std::uint64_t> since)> logTail;
  std::function<core::Result<void>(const StoryWrite&)> storySet;
  // Starts a story section (with the code sent, if any); refused while a story script runs.
  std::function<core::Result<void>(const StoryRun&)> storyRun;
};

} // namespace dwe::app
