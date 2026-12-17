#include "autotest/Autotest.hpp"

#include <CoreLog.hpp>
#include <MapShown.hpp>

#include <algorithm>
#include <format>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

#include "autotest/StepContext.hpp"
#include "autotest/steps/Steps.hpp"
#include "core/ui/Messages.hpp"

namespace dwe::app {
namespace {

using AutotestKind = AutotestStep::Kind;

// The most logic ticks a frame runs while a walk steers (ticksThisFrame): 15 turns a second.
constexpr int SteeredTicks = 4;

bool runStep(const StepContext& context) {
  switch (context.step.kind) {
  case AutotestKind::Wait:
    return runWait(context);
  case AutotestKind::WalkTo:
    return runWalkTo(context);
  case AutotestKind::Menu:
    return runMenu(context);
  case AutotestKind::MenuSelect:
    return runMenuSelect(context);
  case AutotestKind::ExpectSetting:
    return runExpectSetting(context);
  case AutotestKind::ExpectRange:
    return runExpectRange(context);
  case AutotestKind::Screenshot:
    return runScreenshot(context);
  case AutotestKind::RememberFrame:
  case AutotestKind::ExpectFrame:
    return runFrame(context);
  case AutotestKind::Resize:
  case AutotestKind::Fullscreen:
    return runResize(context);
  case AutotestKind::Press:
  case AutotestKind::Release:
  case AutotestKind::Tap:
  case AutotestKind::Axis:
    return runControl(context);
  case AutotestKind::Click:
  case AutotestKind::Hover:
    return runClick(context);
  case AutotestKind::Script:
    return runScript(context);
  case AutotestKind::Remember:
    return runRemember(context);
  case AutotestKind::ExpectChange:
    return runExpectChange(context);
  case AutotestKind::ScriptIf:
    return runScriptIf(context);
  case AutotestKind::When:
    return runWhen(context);
  case AutotestKind::ExpectTextFits:
    return runTextFit(context);
  case AutotestKind::ExpectClear:
    return runClear(context);
  case AutotestKind::Hold:
    return runHold(context);
  case AutotestKind::Show:
    return runShow(context);
  }
  return true;
}

// Whether the step needs a game being played: a walk, or a click on the ground.
bool needsGame(const AutotestStep& step) {
  return step.kind == AutotestKind::WalkTo ||
         (step.kind == AutotestKind::Click && step.text.empty() && !step.windowPoint);
}

} // namespace

// The run's state: the route, the step being run and the parts the steps share.
struct Autotest::Run {
  Run(AutotestRoute read, std::optional<std::filesystem::path> shotsFolder,
      std::vector<std::string> skipped)
      : route(std::move(read)), shots(std::move(shotsFolder)), skipKinds(std::move(skipped)),
        controls(route.gamepadFamily) {}

  AutotestRoute route;
  std::optional<std::filesystem::path> shots;
  std::vector<std::string> skipKinds;
  std::size_t stepIndex = 0;
  std::optional<StepProgress> progress;
  double start = -1.0;
  // The logic ticks run so far, as frame() last heard.
  std::uint64_t ticks = 0;
  Controls controls;
  HoldSchedule holds;
  RunLog log;
  Remembered remembered;
  std::optional<glm::vec3> walkOrder;

  [[nodiscard]] StepContext context(const AutotestHost& host, double now, StepProgress& current) {
    return StepContext{.host = host,
                       .route = route,
                       .step = route.steps[stepIndex],
                       .index = stepIndex,
                       .now = now,
                       .ticks = ticks,
                       .progress = current,
                       .controls = controls,
                       .holds = holds,
                       .log = log,
                       .remembered = remembered,
                       .shots = shots,
                       .walkOrder = walkOrder};
  }

  // Runs the current step, unless --skip-steps skips its kind; true when it is done.
  bool runCurrent(const StepContext& context) {
    const std::string_view kind = autotestStepName(context.step.kind);
    if (std::ranges::find(skipKinds, kind) != skipKinds.end()) {
      log.skip(std::format("step {} ({}) skipped by --skip-steps", stepIndex + 1, kind));
      return true;
    }
    return runStep(context);
  }

  void finishStep(const StepContext& context) {
    const AutotestStep& step = context.step;
    log.stepDone(std::format("[{}/{}] {}{}{}: done in {:.2f} s", stepIndex + 1, route.steps.size(),
                             autotestStepName(step.kind), step.text.empty() ? "" : " ", step.text,
                             context.now - context.progress.start));
    const std::size_t skipped = context.progress.skipBlock ? step.block : 0;
    progress.reset();
    stepIndex += 1 + skipped;
  }

  static void timedOut(const StepContext& context) {
    const AutotestStep& step = context.step;
    // An expected setting says what it read, so a failed run tells the value it was left at.
    const std::string read =
        step.kind == AutotestKind::ExpectSetting || step.kind == AutotestKind::ExpectRange
            ? std::format("; {} is \"{}\"", step.name, context.setting(step.name))
            : std::string{};
    context.fail(std::format("timed out after {:.0f} s; {}{}", step.timeout,
                             whereThePlayerIs(context.host.scene), read));
  }

  StepProgress& beginStep(const AutotestHost& host, double now) {
    StepProgress& begun = progress.emplace();
    begun.start = now;
    begun.startTick = ticks;
    begun.mapSerial = host.scene != nullptr ? host.scene->queries().mapSerial() : 0;
    return begun;
  }

  void advance(const AutotestHost& host, double now) {
    const StepContext current = context(host, now, progress ? *progress : beginStep(host, now));
    const AutotestStep& step = current.step;
    // A step that is done counts even past its timeout: the press that starts a new game ends the
    // step only once its release has gone through, and the load in between can run long.
    if (host.scene == nullptr && needsGame(step)) {
      current.fail(messages::NoGame);
    } else if (runCurrent(current)) {
      finishStep(current);
    } else if (!log.finished() && now - current.progress.start > step.timeout &&
               step.kind != AutotestKind::Wait && step.kind != AutotestKind::Hold) {
      timedOut(current);
    }
  }
};

core::Result<std::unique_ptr<Autotest>> Autotest::load(const std::filesystem::path& route,
                                                       std::optional<std::filesystem::path> shots,
                                                       std::vector<std::string> skipKinds) {
  std::ifstream file{route, std::ios::binary};
  if (!file) {
    return core::fail(std::format("cannot read {}", route.string()));
  }
  const std::string text{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
  auto parsed = parseAutotestRoute(text);
  if (!parsed) {
    return core::fail(std::format("{}: {}", route.string(), parsed.error().message));
  }
  if (parsed->start.settings && parsed->start.settings->is_relative()) {
    parsed->start.settings = route.parent_path() / *parsed->start.settings;
  }
  if (std::error_code missing; parsed->start.settings && !std::filesystem::is_regular_file(
                                                             *parsed->start.settings, missing)) {
    return core::fail(
        std::format("{}: no settings file {}", route.string(), parsed->start.settings->string()));
  }
  if (parsed->start.loadSave && parsed->start.loadSave->is_relative()) {
    parsed->start.loadSave = route.parent_path() / *parsed->start.loadSave;
  }
  if (shots) {
    std::error_code error;
    std::filesystem::create_directories(*shots, error);
    if (error) {
      return core::fail(std::format("cannot make {}: {}", shots->string(), error.message()));
    }
  }
  for (const std::string& kind : skipKinds) {
    if (!isAutotestStepName(kind)) {
      return core::fail(std::format("--skip-steps: unknown step '{}'", kind));
    }
  }
  return std::unique_ptr<Autotest>{
      new Autotest{std::move(*parsed), std::move(shots), std::move(skipKinds)}};
}

Autotest::Autotest(AutotestRoute route, std::optional<std::filesystem::path> shots,
                   std::vector<std::string> skipKinds)
    : RouteStart(route.start, route.device),
      run_(std::make_unique<Run>(std::move(route), std::move(shots), std::move(skipKinds))) {}

Autotest::~Autotest() = default;

void Autotest::frame(const AutotestHost& host, std::uint64_t ticks, double now,
                     std::vector<platform::Event>& events) {
  Run& run = *run_;
  run.controls.gamepad().use(host.platform);
  run.ticks = ticks;
  if (finished()) {
    return;
  }
  if (run.start < 0.0) {
    run.start = now;
    core::logInfo("autotest: route {} ({}), {} steps", run.route.name,
                  autotestDeviceName(run.route.device), run.route.steps.size());
    if (run.route.device == AutotestDevice::Gamepad) {
      static_cast<void>(ensureAutotestGamepad(host, run.controls, run.log));
    }
  }
  if (now - run.start > run.route.timeout) {
    fail(std::format("the route took more than {:.0f} s", run.route.timeout));
    return;
  }
  run.controls.queue().run(ticks, events);
  if (run.controls.queue().empty() && run.stepIndex < run.route.steps.size()) {
    run.advance(host, now);
    run.controls.queue().run(ticks, events);
  }
  if (!finished() && run.stepIndex >= run.route.steps.size() && run.controls.queue().empty()) {
    run.log.finish();
  }
}

void Autotest::feedTick(std::uint64_t tick, input::InputState& input) {
  run_->holds.feed(tick, input);
}

void Autotest::mapChanged(const MapChangeTiming& timing) {
  run_->log.mapChanged(timing);
}

int Autotest::ticksThisFrame(int ticks) const {
  const Run& run = *run_;
  if (finished() || run.stepIndex >= run.route.steps.size()) {
    return ticks;
  }
  const AutotestStep& step = run.route.steps[run.stepIndex];
  if (step.kind != AutotestKind::WalkTo ||
      step.device.value_or(run.route.device) == AutotestDevice::Mouse) {
    return ticks;
  }
  return std::min(ticks, SteeredTicks);
}

bool Autotest::finished() const {
  return run_->log.finished();
}

std::optional<glm::vec3> Autotest::takeWalkOrder() {
  return std::exchange(run_->walkOrder, std::nullopt);
}

void Autotest::summarize(const AutotestHost& host) const {
  run_->log.summarize(run_->route, *host.stats);
}

int Autotest::verdict(std::optional<std::uint64_t> validationMessages) const {
  return run_->log.verdict(run_->skipKinds, validationMessages);
}

void Autotest::fail(std::string message) {
  run_->log.fail(std::move(message));
}

} // namespace dwe::app
