#include "remote/ControlLink.hpp"

#include "run/RunTools.hpp"

namespace dwe::app {

ControlLink::ControlLink(const ControlActions::Deps& actions, const ControlLoads::Deps& loads)
    : tools_{actions.tools}, actions_{actions}, loads_{loads} {
  if (tools_.controlSocket) {
    control_ = std::make_unique<RemoteControl>(host(), loads.options.controlPaused);
  }
}

ControlHost ControlLink::host() {
  return ControlHost{
      .status = [this] { return actions_.status(); },
      .state = [this] { return actions_.state(); },
      .runScript = [this](std::string_view code) { return loads_.runScript(code); },
      .load = [this](const ControlRequest& request) { return loads_.load(request); },
      .screenshot = [this](const std::filesystem::path& path,
                           ControlShotDone done) { loads_.screenshot(path, std::move(done)); },
      .trace =
          [this](const std::optional<std::filesystem::path>& path) { return loads_.trace(path); },
      .quit = [this] { loads_.quit(); },
      .rescan = [this] { return actions_.rescan(); },
      .reloadMap = [this](std::optional<std::int32_t> exit) { return actions_.reloadMap(exit); },
      .storyState = [this] { return actions_.storyState(); },
      .overlay = [this](std::optional<bool> on) { return actions_.overlay(on); },
      .live = [this] { return actions_.live(); },
      .previewMap = [this](const ControlRequest& request) { return actions_.previewMap(request); },
      .previewClear = [this] { return actions_.previewClear(); },
      .logTail = [this](std::optional<std::uint64_t> since) { return actions_.logTail(since); },
      .storySet = [this](const StoryWrite& write) { return actions_.storySet(write); },
      .storyRun = [this](const StoryRun& run) { return actions_.storyRun(run); },
  };
}

void ControlLink::receive() {
  if (!control_) {
    return;
  }
  for (const ControlLine& line : tools_.controlSocket->receive()) {
    control_->receive(line.client, line.text);
  }
  for (const std::uint64_t gone : tools_.controlSocket->takeGone()) {
    control_->forget(gone);
  }
  reply();
}

void ControlLink::afterFrame(std::uint64_t ticksRun) {
  if (!control_) {
    return;
  }
  control_->afterFrame(ticksRun);
  reply();
}

void ControlLink::reply() {
  for (const ControlReply& reply : control_->takeReplies()) {
    tools_.controlSocket->send(reply.client, reply.line);
  }
}

} // namespace dwe::app
