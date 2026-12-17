#include "RemoteControl.hpp"

#include <algorithm>
#include <format>
#include <utility>

#include "ControlHostCommands.hpp"

namespace dwe::app {

using RemoteRequestKind = ControlRequest::Kind;

RemoteControl::RemoteControl(ControlHost host, bool paused)
    : host_{std::move(host)},
      pace_{.ticks = 0, .paused = paused, .drawAlpha = std::nullopt, .pending = 0} {}

void RemoteControl::receive(std::uint64_t client, std::string_view line) {
  ParsedControlRequest parsed = parseControlRequest(line);
  const std::string id = writeJson(parsed.id);
  if (!parsed.request) {
    outbox_.fail(client, id, parsed.request.error().message);
    return;
  }
  handle(client, id, *parsed.request);
}

void RemoteControl::handle(std::uint64_t client, const std::string& id,
                           const ControlRequest& request) {
  if (handleHere(client, id, request)) {
    return;
  }
  const auto fields = hostReply(host_, request, pace_, namesJson(keys_.heldNames()));
  if (!fields) {
    outbox_.fail(client, id, fields.error().message);
    return;
  }
  outbox_.reply(client, id, *fields);
}

bool RemoteControl::handleHere(std::uint64_t client, const std::string& id,
                               const ControlRequest& request) {
  switch (request.kind) {
  case RemoteRequestKind::Press:
    press(client, id, request);
    return true;
  case RemoteRequestKind::Advance:
    advance(client, id, request);
    return true;
  case RemoteRequestKind::Hold:
    keys_.hold(request.keys, request.keyNames);
    outbox_.reply(client, id, std::format(R"(,"held":{})", namesJson(keys_.heldNames())));
    return true;
  case RemoteRequestKind::Release:
    keys_.release(request.keys);
    outbox_.reply(client, id, std::format(R"(,"held":{})", namesJson(keys_.heldNames())));
    return true;
  case RemoteRequestKind::Pause:
  case RemoteRequestKind::Resume:
    pace_.paused = request.kind == RemoteRequestKind::Pause;
    pace_.pending = 0;
    pace_.drawAlpha = pace_.paused ? request.alpha : std::nullopt;
    [[fallthrough]];
  case RemoteRequestKind::Status:
    outbox_.reply(client, id, statusFields(host_.status(), pace_, namesJson(keys_.heldNames())));
    return true;
  case RemoteRequestKind::Screenshot:
    host_.screenshot(*request.path, outbox_.replyOnShot(client, id));
    return true;
  case RemoteRequestKind::Quit:
    outbox_.reply(client, id, "");
    host_.quit();
    return true;
  default:
    return false;
  }
}

void RemoteControl::press(std::uint64_t client, const std::string& id,
                          const ControlRequest& request) {
  const ControlKeys::Span span = keys_.press(pace_.ticks, request.ticks, request.keys);
  if (pace_.paused) {
    pace_.pending = std::max(pace_.pending, span.to - pace_.ticks);
  }
  outbox_.replyAt(client, id, span.to,
                  std::format(R"(,"keys":{},"from":{},"ticks":{})", namesJson(request.keyNames),
                              span.from, request.ticks));
}

void RemoteControl::advance(std::uint64_t client, const std::string& id,
                            const ControlRequest& request) {
  if (pace_.paused) {
    pace_.pending += request.ticks;
  }
  // Zero ticks: the reply goes out with this frame's.
  outbox_.replyAt(client, id, pace_.ticks + (pace_.paused ? pace_.pending : request.ticks),
                  std::format(R"(,"advanced":{})", request.ticks));
}

int RemoteControl::ticksThisFrame(int stepTicks) {
  if (!pace_.paused) {
    return stepTicks;
  }
  const auto ticks = std::min<std::uint64_t>(pace_.pending, AdvanceTicksPerFrame);
  pace_.pending -= ticks;
  return static_cast<int>(ticks);
}

void RemoteControl::afterFrame(std::uint64_t ticksRun) {
  pace_.ticks = ticksRun;
  outbox_.settle(ticksRun);
}

} // namespace dwe::app
