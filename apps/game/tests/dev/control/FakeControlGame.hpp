#pragma once

#include <dwe/platform/events.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "dev/control/RemoteControl.hpp"

namespace dwe::app::testing {

inline constexpr const char* TraceLine =
    R"({"src":"dwe","f":120,"time":2.0000,"in":4096,"map":"twna01","mode":"field",)"
    R"("player":{"x":256,"y":0,"z":-1285,"yaw":1024},)"
    R"("npcs":[{"x":-839,"y":0,"z":2210,"yaw":2048,"id":11},{"x":5,"y":0,"z":6,"yaw":0,"id":6}]})";

// A game that records what the control channel asks of it.
struct FakeControlGame {
  std::optional<std::string> state = std::string{TraceLine};
  std::vector<std::string> scripts;
  std::vector<std::string> loads;
  std::optional<std::string> trace;
  ControlShotDone shot;
  bool quit = false;
  int rescans = 0;
  std::vector<std::optional<std::int32_t>> reloads;
  bool overlayOn = false;
  std::vector<std::string> previews;
  std::vector<StoryWrite> writes;
  std::vector<StoryRun> runs;
  bool storyBusy = false;

  ControlHost host();

private:
  void addGameCalls(ControlHost& host);
  void addEditorCalls(ControlHost& host);
  void addStoryCalls(ControlHost& host);
};

// The reply lines, whoever they go to.
std::vector<std::string> replyLines(RemoteControl& control);

// A key going down (true) or up.
using KeyChanges = std::vector<std::pair<platform::KeyCode, bool>>;

// The key changes the channel gives the input before the tick `at`.
KeyChanges keysBefore(RemoteControl& control, std::uint64_t at);

} // namespace dwe::app::testing
