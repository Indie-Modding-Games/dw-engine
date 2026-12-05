#include "remote/ControlActions.hpp"

#include <format>

#include "debug/MapOverlay.hpp"
#include "field/scene/FieldParts.hpp"
#include "flow/MovieFlow.hpp"
#include "flow/NewGameFlow.hpp"
#include "platform/PlatformShell.hpp"
#include "run/RunTools.hpp"
#include "state_trace.hpp"
#include "story_state_json.hpp"

namespace dwe::app {

std::string ControlActions::modeOver() const {
  if (deps_.movies.playing()) {
    return "movie";
  }
  if (deps_.newGame.interview() != nullptr) {
    return "interview";
  }
  return deps_.flow.playing() == nullptr ? "title" : "";
}

core::Result<PlaySession*> ControlActions::playing() const {
  PlaySession* play = deps_.flow.playing();
  if (play == nullptr) {
    return core::fail("no game is being played");
  }
  return play;
}

ControlStatus ControlActions::status() const {
  ControlStatus now;
  now.textures = deps_.shell.renderer().bindless().used();
  now.gpuBytes = rhi::allocatedBytes(deps_.shell.device());
  now.overlay = deps_.overlay.shown();
  now.clients = deps_.tools.controlSocket->clients();
  now.mode = modeOver();
  if (const PlaySession* play = deps_.flow.playing()) {
    const TraceFrame frame = play->traceFrame(deps_.state.ticksRun, deps_.input);
    now.map = frame.map;
    if (now.mode.empty()) {
      now.mode = frame.battle ? "battle" : "field";
    }
    if (const auto& preview = play->scene().parts().maps.mapPreviewer.preview()) {
      now.preview = preview->map;
    }
  }
  return now;
}

std::optional<std::string> ControlActions::state() const {
  const PlaySession* play = deps_.flow.playing();
  if (play == nullptr) {
    return std::nullopt;
  }
  return traceLine(play->traceFrame(deps_.state.ticksRun, deps_.input));
}

ControlLive ControlActions::live() const {
  const PlaySession* play = deps_.flow.playing();
  ControlLive live = play != nullptr ? play->live() : ControlLive{};
  if (std::string over = modeOver(); !over.empty()) {
    live.mode = std::move(over);
  }
  live.log = deps_.tools.controlLog->newest();
  return live;
}

bool ControlActions::overlay(std::optional<bool> on) {
  return deps_.overlay.show(on);
}

core::Result<void> ControlActions::rescan() {
  return deps_.shell.content().rescan();
}

core::Result<ControlReload> ControlActions::reloadMap(std::optional<std::int32_t> exit) {
  auto play = playing();
  if (!play) {
    return std::unexpected{play.error()};
  }
  if (auto editable = (*play)->mapEditable(); !editable) {
    return std::unexpected{editable.error()};
  }
  // A map editor saved new files: the packs are listed again first.
  if (auto rescanned = rescan(); !rescanned) {
    return std::unexpected{rescanned.error()};
  }
  // ... and the texts read again, for the lines a story patch brings or changes.
  localization::Catalog& texts = deps_.shell.texts();
  if (auto reread = texts.setLanguage(std::string{texts.language()}); !reread) {
    return std::unexpected{reread.error()};
  }
  if (auto reloaded = (*play)->reloadMap(exit); !reloaded) {
    return std::unexpected{reloaded.error()};
  }
  return ControlReload{.map = (*play)->scene().field().terrain().mapId(), .exit = exit};
}

core::Result<std::string> ControlActions::storyState() const {
  return playing().transform(
      [](const PlaySession* play) { return storyStateJson(play->storyStateView()); });
}

core::Result<void> ControlActions::storySet(const StoryWrite& write) {
  return playing().and_then([&](PlaySession* play) { return play->storySet(write); });
}

core::Result<void> ControlActions::storyRun(const StoryRun& run) {
  return playing().and_then([&](PlaySession* play) { return play->storyRun(run); });
}

core::Result<ControlPreview> ControlActions::previewMap(const ControlRequest& request) {
  auto play = playing();
  if (!play) {
    return std::unexpected{play.error()};
  }
  auto previewed = (*play)->previewMap(request.text, request.patch, request.pack);
  if (!previewed) {
    return std::unexpected{previewed.error()};
  }
  return ControlPreview{.map = request.text, .reentered = *previewed};
}

core::Result<ControlPreviewCleared> ControlActions::previewClear() {
  PlaySession* play = deps_.flow.playing();
  if (play == nullptr) {
    return ControlPreviewCleared{.map = {}, .cleared = false};
  }
  auto cleared = play->clearPreview();
  if (!cleared) {
    return std::unexpected{cleared.error()};
  }
  return ControlPreviewCleared{.map = play->scene().field().terrain().mapId(), .cleared = *cleared};
}

ControlLogTail ControlActions::logTail(std::optional<std::uint64_t> since) const {
  return deps_.tools.controlLog->after(since);
}

} // namespace dwe::app
