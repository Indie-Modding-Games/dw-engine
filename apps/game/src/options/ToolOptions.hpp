#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace dwe::app {

// The runs without a player: the tools that quit at once, the scripted routes and the debug
// channel.
struct ToolOptions {
  // Set by --list-saves: log the save slots and quit, without a window.
  bool listSaves = false;
  // Set by --check-content: open every asset of the folder's packs and quit, without a window.
  bool checkContent = false;
  // Set by --check-system: print whether this computer's GPU can run the renderer and quit,
  // without a window or content (rhi/system_check.hpp; the launcher reads it before playing).
  bool checkSystem = false;
  // Set by --launcher-flags: print the options a launcher may pass and quit (LauncherFlags).
  bool launcherFlags = false;
  // Set by --dump-signs <map>[,<map>...]: write the maps' images and their signs to --shots and
  // quit, without a window (sign_dump.hpp).
  std::vector<std::string> dumpSigns;
  // A scripted run (--autotest <route.yaml>), and where its screenshots go (--shots <folder>).
  std::optional<std::filesystem::path> autotest;
  std::optional<std::filesystem::path> shots;
  // Kinds of steps to skip, where the screen cannot run them (--skip-steps fullscreen on an X
  // server without a window manager).
  std::vector<std::string> skipSteps;
  // A line per logic tick of where the characters and the fighters stand (--trace <file>,
  // state_trace.hpp), to compare a run with the original's.
  std::optional<std::filesystem::path> trace;
  // Where the drawn clips are kept, for a run without the user's settings (--drawn-clips
  // <file.pak>, drawn_clips/DrawnClipsStart.hpp).
  std::optional<std::filesystem::path> drawnClips;
  // Writes the game's mix to a WAV file instead of the sound device (--audio-capture <file.wav>).
  std::optional<std::filesystem::path> audioCapture;
  // Where the debug control channel listens (--control <path> or tcp:<port>, remote_control.hpp,
  // control_socket.hpp), and whether the logic waits paused for it before its first tick
  // (--control-paused).
  std::optional<std::string> control;
  bool controlPaused = false;
};

} // namespace dwe::app
