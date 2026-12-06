#include "FakeControlGame.hpp"

#include <doctest/doctest.h>

#include <filesystem>
#include <string_view>

namespace dwe::app::testing {

namespace {

ControlStatus fieldStatus() {
  return ControlStatus{.mode = "field",
                       .map = "twna01",
                       .textures = std::nullopt,
                       .gpuBytes = std::nullopt,
                       .overlay = std::nullopt,
                       .clients = std::nullopt,
                       .preview = std::nullopt};
}

ControlLive fieldLive() {
  return ControlLive{
      .mode = "field",
      .map = "twna01",
      .busy = true,
      .preview = "twna01",
      .log = 3,
      .player = ControlPose{.x = 256.0F, .y = 0.0F, .z = 1285.5F, .yaw = 1.5F},
      .partner = std::nullopt,
      .npcs = {{.id = 11, .pose = {.x = -839.0F, .y = 0.0F, .z = -2210.0F, .yaw = 0.0F}}},
      .players = {},
      .view = ControlView{.x = 12.0F, .y = 0.0F, .width = 320.0F, .height = 240.0F}};
}

ControlLogTail twoEntries(std::optional<std::uint64_t> since) {
  ControlLogTail tail{.next = 2, .entries = {}};
  if (!since || *since < 1) {
    tail.entries.push_back({.seq = 1, .error = false, .text = "a \"warning\""});
  }
  if (!since || *since < 2) {
    tail.entries.push_back({.seq = 2, .error = true, .text = "an error"});
  }
  return tail;
}

} // namespace

ControlHost FakeControlGame::host() {
  ControlHost host;
  addGameCalls(host);
  addEditorCalls(host);
  addStoryCalls(host);
  return host;
}

void FakeControlGame::addGameCalls(ControlHost& host) {
  host.status = [] { return fieldStatus(); };
  host.state = [this] { return state; };
  host.runScript = [this](std::string_view code) -> core::Result<void> {
    scripts.emplace_back(code);
    return {};
  };
  host.load = [this](const ControlRequest& request) -> core::Result<void> {
    loads.push_back(request.path ? request.path->string() : "scene " + request.text);
    return {};
  };
  host.screenshot = [this](const std::filesystem::path&, ControlShotDone done) {
    shot = std::move(done);
  };
  host.trace = [this](const std::optional<std::filesystem::path>& path) -> core::Result<void> {
    trace = path ? path->string() : "stopped";
    return {};
  };
  host.quit = [this] { quit = true; };
  host.live = [] { return fieldLive(); };
  host.logTail = twoEntries;
}

void FakeControlGame::addEditorCalls(ControlHost& host) {
  host.rescan = [this]() -> core::Result<void> {
    ++rescans;
    return {};
  };
  host.reloadMap = [this](std::optional<std::int32_t> exit) -> core::Result<ControlReload> {
    reloads.push_back(exit);
    if (exit == 9) {
      return core::fail("map 'twna01' has no exit 9");
    }
    return ControlReload{.map = "twna01", .exit = exit};
  };
  host.overlay = [this](std::optional<bool> on) {
    overlayOn = on.value_or(!overlayOn);
    return overlayOn;
  };
  host.previewMap = [this](const ControlRequest& request) -> core::Result<ControlPreview> {
    previews.push_back(request.text + "|" + request.patch + "|" + request.pack.value_or("-"));
    if (request.text != "twna01") {
      return core::fail("the game shows twna01, not " + request.text);
    }
    return ControlPreview{.map = request.text,
                          .reentered = !request.patch.starts_with("collision")};
  };
  host.previewClear = [this]() -> core::Result<ControlPreviewCleared> {
    const bool had = !previews.empty();
    previews.clear();
    return ControlPreviewCleared{.map = "twna01", .cleared = had};
  };
}

void FakeControlGame::addStoryCalls(ControlHost& host) {
  host.storyState = []() -> core::Result<std::string> {
    return std::string{R"({"triggers":[1,7],"variables":{"3":2},"script":{"busy":false}})"};
  };
  host.storySet = [this](const StoryWrite& write) -> core::Result<void> {
    if (storyBusy) {
      return core::fail("a story script is running");
    }
    writes.push_back(write);
    return {};
  };
  host.storyRun = [this](const StoryRun& run) -> core::Result<void> {
    if (storyBusy) {
      return core::fail("a story script is running");
    }
    runs.push_back(run);
    return {};
  };
}

std::vector<std::string> replyLines(RemoteControl& control) {
  std::vector<std::string> out;
  for (ControlReply& reply : control.takeReplies()) {
    out.push_back(std::move(reply.line));
  }
  return out;
}

KeyChanges keysBefore(RemoteControl& control, std::uint64_t at) {
  std::vector<platform::KeyChanged> changes;
  control.beforeTick(at, changes);
  KeyChanges out;
  for (const platform::KeyChanged& change : changes) {
    CHECK_FALSE(change.repeat);
    out.emplace_back(change.key, change.down);
  }
  return out;
}

} // namespace dwe::app::testing
