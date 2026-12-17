#include "ControlHostCommands.hpp"

#include <PlaceCommand.hpp>

#include <format>
#include <string_view>

#include "ControlRequestFields.hpp"

namespace dwe::app {

namespace {

using HostCommandKind = ControlRequest::Kind;
using Reply = core::Result<std::string>;

Reply pickedJson(const Reply& text, std::string_view path) {
  if (!text) {
    return text;
  }
  auto parsed = parseJson(*text);
  if (!parsed) {
    return std::unexpected{parsed.error()};
  }
  auto picked = selectJson(*parsed, path);
  if (!picked) {
    return std::unexpected{picked.error()};
  }
  return writeJson(*picked);
}

Reply state(const ControlHost& host, const ControlRequest& request, const ControlPace& pace) {
  const auto line = host.state();
  if (!line) {
    return core::fail(std::format("no game is being played (mode {})", host.status().mode));
  }
  auto picked = pickedJson(*line, request.text);
  if (!picked) {
    return picked;
  }
  return std::format(R"(,"tick":{},"state":{})", pace.ticks, *picked);
}

Reply script(const ControlHost& host, const ControlRequest& request) {
  std::string code = request.text;
  if (request.kind != HostCommandKind::Script) {
    auto argument = scriptArgument(request.text);
    if (!argument) {
      return argument;
    }
    // "battle" is battle_trigger.hpp's BattleCommand, which brings the battle's headers along.
    const std::string_view call =
        request.kind == HostCommandKind::Place ? PlaceCommand : std::string_view{"battle"};
    code = std::format("{}({})", call, *argument);
  }
  if (auto ran = host.runScript(code); !ran) {
    return std::unexpected{ran.error()};
  }
  return std::format(R"(,"ran":{})", jsonString(code));
}

Reply load(const ControlHost& host, const ControlRequest& request, const ControlPace& pace,
           const std::string& held) {
  if (auto loaded = host.load(request); !loaded) {
    return std::unexpected{loaded.error()};
  }
  return statusFields(host.status(), pace, held);
}

Reply trace(const ControlHost& host, const ControlRequest& request) {
  if (auto traced = host.trace(request.path); !traced) {
    return std::unexpected{traced.error()};
  }
  return request.path ? std::format(R"(,"trace":{})", jsonString(request.path->string()))
                      : std::string{R"(,"trace":null)"};
}

Reply rescan(const ControlHost& host) {
  if (!host.rescan) {
    return core::fail("rescan: this game cannot list its packs again");
  }
  if (auto rescanned = host.rescan(); !rescanned) {
    return core::fail(std::format("rescan: {}", rescanned.error().message));
  }
  return std::string{};
}

Reply reloadMap(const ControlHost& host, const ControlRequest& request, const ControlPace& pace) {
  if (!host.reloadMap) {
    return core::fail("reload_map: this game cannot reload its map");
  }
  auto reloaded = host.reloadMap(request.exit);
  if (!reloaded) {
    return core::fail(std::format("reload_map: {}", reloaded.error().message));
  }
  return std::format(R"(,"map":{},"exit":{},"tick":{})", jsonString(reloaded->map),
                     reloaded->exit ? std::to_string(*reloaded->exit) : "null", pace.ticks);
}

Reply storyState(const ControlHost& host, const ControlRequest& request, const ControlPace& pace) {
  if (!host.storyState) {
    return core::fail("story_state: this game has no story to show");
  }
  auto text = host.storyState();
  if (!text) {
    return core::fail(std::format("story_state: {}", text.error().message));
  }
  auto picked = pickedJson(*text, request.text);
  if (!picked) {
    return picked;
  }
  return std::format(R"(,"tick":{},"story":{})", pace.ticks, *picked);
}

Reply overlay(const ControlHost& host, const ControlRequest& request) {
  if (!host.overlay) {
    return core::fail("overlay: this game has no map overlay");
  }
  return std::format(R"(,"overlay":{})", host.overlay(request.on) ? "true" : "false");
}

Reply live(const ControlHost& host, const ControlPace& pace) {
  if (!host.live) {
    return core::fail("live: this game cannot say where everyone stands");
  }
  return liveFields(host.live(), pace);
}

Reply previewMap(const ControlHost& host, const ControlRequest& request, const ControlPace& pace) {
  if (!host.previewMap) {
    return core::fail("preview_map: this game cannot preview a map");
  }
  auto previewed = host.previewMap(request);
  if (!previewed) {
    return core::fail(std::format("preview_map: {}", previewed.error().message));
  }
  return std::format(R"(,"map":{},"applied":{},"tick":{})", jsonString(previewed->map),
                     previewed->reentered ? R"("reentered")" : R"("collision")", pace.ticks);
}

Reply previewClear(const ControlHost& host) {
  if (!host.previewClear) {
    return core::fail("preview_clear: this game cannot preview a map");
  }
  auto cleared = host.previewClear();
  if (!cleared) {
    return core::fail(std::format("preview_clear: {}", cleared.error().message));
  }
  return std::format(R"(,"map":{},"cleared":{})", jsonString(cleared->map), cleared->cleared);
}

Reply logTail(const ControlHost& host, const ControlRequest& request) {
  if (!host.logTail) {
    return core::fail("log_tail: this game keeps no log for the channel");
  }
  return logTailFields(host.logTail(request.since));
}

Reply storySet(const ControlHost& host, const ControlRequest& request) {
  if (!host.storySet) {
    return core::fail("story_set: this game has no story to write");
  }
  if (auto written = host.storySet(request.story); !written) {
    return core::fail(std::format("story_set: {}", written.error().message));
  }
  const bool trigger = request.story.kind == StoryWrite::Kind::Trigger;
  return std::format(R"(,"kind":{},"number":{},"value":{})", trigger ? R"("trigger")" : R"("var")",
                     request.story.number,
                     trigger ? std::string{request.story.value != 0 ? "true" : "false"}
                             : std::to_string(request.story.value));
}

Reply storyRun(const ControlHost& host, const ControlRequest& request) {
  if (!host.storyRun) {
    return core::fail("story_run: this game has no story to run");
  }
  if (auto ran = host.storyRun(request.run); !ran) {
    return core::fail(std::format("story_run: {}", ran.error().message));
  }
  return std::format(R"(,"script":{},"section":{},"sent":{})", request.run.script,
                     request.run.section, request.run.code ? "true" : "false");
}

} // namespace

Reply hostReply(const ControlHost& host, const ControlRequest& request, const ControlPace& pace,
                const std::string& held) {
  switch (request.kind) {
  case HostCommandKind::State:
    return state(host, request, pace);
  case HostCommandKind::Script:
  case HostCommandKind::Place:
  case HostCommandKind::Battle:
    return script(host, request);
  case HostCommandKind::Load:
    return load(host, request, pace, held);
  case HostCommandKind::Trace:
    return trace(host, request);
  case HostCommandKind::Rescan:
    return rescan(host);
  case HostCommandKind::ReloadMap:
    return reloadMap(host, request, pace);
  case HostCommandKind::StoryState:
    return storyState(host, request, pace);
  case HostCommandKind::Overlay:
    return overlay(host, request);
  case HostCommandKind::Live:
    return live(host, pace);
  case HostCommandKind::PreviewMap:
    return previewMap(host, request, pace);
  case HostCommandKind::PreviewClear:
    return previewClear(host);
  case HostCommandKind::LogTail:
    return logTail(host, request);
  case HostCommandKind::StorySet:
    return storySet(host, request);
  case HostCommandKind::StoryRun:
    return storyRun(host, request);
  default:
    return core::fail("the dispatcher answers this request itself");
  }
}

} // namespace dwe::app
