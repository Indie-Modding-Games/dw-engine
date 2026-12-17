#include "ControlRequest.hpp"

#include <PlaceCommand.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <utility>

#include "ControlRequestFields.hpp"

namespace dwe::app {

namespace {

using RequestKind = ControlRequest::Kind;
using RequestFieldReader = core::Result<void> (*)(const JsonValue&, ControlRequest&);

// A press with no length holds its keys for a tenth of a second.
constexpr std::uint64_t DefaultPressTicks = 6;
// The largest whole number a JSON number holds exactly.
constexpr double LastExactNumber = 9007199254740992.0;

template <typename Value>
core::Result<void> store(core::Result<Value> read, Value& into) {
  if (!read) {
    return std::unexpected{read.error()};
  }
  into = std::move(*read);
  return {};
}

bool present(const JsonValue& request, std::string_view key) {
  const JsonValue* value = request.find(key);
  return value != nullptr && !value->isNull();
}

core::Result<void> readNothing(const JsonValue& /*request*/, ControlRequest& /*out*/) {
  return {};
}

core::Result<void> readOptionalPathText(const JsonValue& request, ControlRequest& out) {
  if (!present(request, "path")) {
    return {};
  }
  return store(textField(request, "path"), out.text);
}

core::Result<void> readPathAt(const JsonValue& request, ControlRequest& out, std::string_view key) {
  auto text = textField(request, key);
  if (!text) {
    return std::unexpected{text.error()};
  }
  out.path = std::filesystem::path{*text};
  return {};
}

core::Result<void> readPress(const JsonValue& request, ControlRequest& out) {
  core::Result<void> read = readKeys(request, out, true);
  const auto ticks = ticksField(request, DefaultPressTicks);
  if (read && !ticks) {
    read = std::unexpected{ticks.error()};
  }
  out.ticks = ticks.value_or(0);
  if (read && out.ticks == 0) {
    read = core::fail("a press lasts at least one tick");
  }
  return read;
}

core::Result<void> readHoldRequest(const JsonValue& request, ControlRequest& out) {
  return readKeys(request, out, true);
}

core::Result<void> readRelease(const JsonValue& request, ControlRequest& out) {
  return readKeys(request, out, false);
}

core::Result<void> readPause(const JsonValue& request, ControlRequest& out) {
  if (!present(request, "alpha")) {
    return {};
  }
  const double* number = request.find("alpha")->number();
  if (number == nullptr || *number < 0.0 || *number > 1.0) {
    return core::fail("'alpha' must be a number from 0 to 1");
  }
  out.alpha = *number;
  return {};
}

core::Result<void> readAdvance(const JsonValue& request, ControlRequest& out) {
  if (request.find("ticks") == nullptr) {
    return core::fail("'ticks' is missing");
  }
  const auto ticks = ticksField(request, 0);
  out.ticks = ticks.value_or(0);
  return ticks ? core::Result<void>{} : std::unexpected{ticks.error()};
}

core::Result<void> readScreenshot(const JsonValue& request, ControlRequest& out) {
  return readPathAt(request, out, "path");
}

core::Result<void> readScript(const JsonValue& request, ControlRequest& out) {
  return store(textField(request, "code"), out.text);
}

core::Result<void> readPlace(const JsonValue& request, ControlRequest& out) {
  if (auto read = store(textField(request, "text"), out.text); !read) {
    return read;
  }
  if (auto placement = placementFromText(out.text); !placement) {
    return std::unexpected{placement.error()};
  }
  return {};
}

core::Result<void> readBattle(const JsonValue& request, ControlRequest& out) {
  return store(textField(request, "target"), out.text);
}

core::Result<void> readLoad(const JsonValue& request, ControlRequest& out) {
  const bool save = request.find("save") != nullptr;
  const bool scene = request.find("scene") != nullptr;
  if (save == scene) {
    return core::fail("load takes 'save' (a save file) or 'scene' (a map id), one of them");
  }
  return save ? readPathAt(request, out, "save") : store(textField(request, "scene"), out.text);
}

core::Result<void> readTrace(const JsonValue& request, ControlRequest& out) {
  return present(request, "path") ? readPathAt(request, out, "path") : core::Result<void>{};
}

core::Result<void> readReloadMap(const JsonValue& request, ControlRequest& out) {
  auto exit = exitField(request);
  out.exit = exit.value_or(std::nullopt);
  return exit ? core::Result<void>{} : std::unexpected{exit.error()};
}

core::Result<void> readOverlay(const JsonValue& request, ControlRequest& out) {
  if (!present(request, "on")) {
    return {};
  }
  const bool* on = request.find("on")->boolean();
  if (on == nullptr) {
    return core::fail("'on' must be true or false");
  }
  out.on = *on;
  return {};
}

core::Result<void> readPreviewMap(const JsonValue& request, ControlRequest& out) {
  if (auto read = store(textField(request, "map"), out.text); !read) {
    return read;
  }
  const JsonValue* patch = request.find("patch");
  if (patch == nullptr || patch->text() == nullptr) {
    return core::fail("'patch' must be the patch's YAML text");
  }
  // An empty patch changes nothing: the map as the packs give it, still a preview.
  out.patch = patch->text()->empty() ? std::string{"{}"} : *patch->text();
  if (!present(request, "pack")) {
    return {};
  }
  auto named = textField(request, "pack");
  out.pack = named.value_or(std::string{});
  return named ? core::Result<void>{} : std::unexpected{named.error()};
}

core::Result<void> readLogTail(const JsonValue& request, ControlRequest& out) {
  if (!present(request, "since")) {
    return {};
  }
  auto seq = wholeField(*request.find("since"), "since", LastExactNumber);
  out.since = seq.value_or(0);
  return seq ? core::Result<void>{} : std::unexpected{seq.error()};
}

core::Result<void> readStorySet(const JsonValue& request, ControlRequest& out) {
  auto write = storyWriteField(request);
  out.story = write.value_or(StoryWrite{});
  return write ? core::Result<void>{} : std::unexpected{write.error()};
}

core::Result<void> readStoryRun(const JsonValue& request, ControlRequest& out) {
  auto run = storyRunField(request);
  out.run = run.value_or(StoryRun{});
  return run ? core::Result<void>{} : std::unexpected{run.error()};
}

struct CommandName {
  std::string_view name;
  RequestKind kind;
  RequestFieldReader read;
};

constexpr std::array Commands{
    CommandName{"status", RequestKind::Status, readNothing},
    CommandName{"state", RequestKind::State, readOptionalPathText},
    CommandName{"press", RequestKind::Press, readPress},
    CommandName{"hold", RequestKind::Hold, readHoldRequest},
    CommandName{"release", RequestKind::Release, readRelease},
    CommandName{"pause", RequestKind::Pause, readPause},
    CommandName{"resume", RequestKind::Resume, readNothing},
    CommandName{"advance", RequestKind::Advance, readAdvance},
    CommandName{"screenshot", RequestKind::Screenshot, readScreenshot},
    CommandName{"script", RequestKind::Script, readScript},
    CommandName{"place", RequestKind::Place, readPlace},
    CommandName{"battle", RequestKind::Battle, readBattle},
    CommandName{"load", RequestKind::Load, readLoad},
    CommandName{"trace", RequestKind::Trace, readTrace},
    CommandName{"quit", RequestKind::Quit, readNothing},
    CommandName{"rescan", RequestKind::Rescan, readNothing},
    CommandName{"reload_map", RequestKind::ReloadMap, readReloadMap},
    CommandName{"story_state", RequestKind::StoryState, readOptionalPathText},
    CommandName{"overlay", RequestKind::Overlay, readOverlay},
    CommandName{"live", RequestKind::Live, readNothing},
    CommandName{"preview_map", RequestKind::PreviewMap, readPreviewMap},
    CommandName{"preview_clear", RequestKind::PreviewClear, readNothing},
    CommandName{"log_tail", RequestKind::LogTail, readLogTail},
    CommandName{"story_set", RequestKind::StorySet, readStorySet},
    CommandName{"story_run", RequestKind::StoryRun, readStoryRun},
};

std::string commandList() {
  std::string out;
  for (const CommandName& command : Commands) {
    out += out.empty() ? "" : ", ";
    out += command.name;
  }
  return out;
}

core::Result<ControlRequest> requestFrom(const JsonValue& request) {
  if (request.object() == nullptr) {
    return core::fail("a request is a JSON object");
  }
  const JsonValue* command = request.find("cmd");
  if (command == nullptr || command->text() == nullptr) {
    return core::fail(std::format("'cmd' is missing; one of {}", commandList()));
  }
  const auto known = std::ranges::find(Commands, *command->text(), &CommandName::name);
  if (known == Commands.end()) {
    return core::fail(std::format("unknown cmd '{}'; one of {}", *command->text(), commandList()));
  }
  ControlRequest out;
  out.kind = known->kind;
  if (auto read = known->read(request, out); !read) {
    return core::fail(std::format("{}: {}", known->name, read.error().message));
  }
  return out;
}

} // namespace

ParsedControlRequest parseControlRequest(std::string_view line) {
  auto parsed = parseJson(line);
  if (!parsed) {
    return {.id = JsonValue{nullptr}, .request = std::unexpected{parsed.error()}};
  }
  const JsonValue* id = parsed->find("id");
  return {.id = id != nullptr ? *id : JsonValue{nullptr}, .request = requestFrom(*parsed)};
}

} // namespace dwe::app
