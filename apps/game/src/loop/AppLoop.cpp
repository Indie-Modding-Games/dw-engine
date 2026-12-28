#include "loop/AppLoop.hpp"

#include <CoreLog.hpp>
#include <PlatformMemory.hpp>

#include <format>
#include <string>
#include <string_view>

#include "loop/FrameStages.hpp"
#include "loop/TickStages.hpp"
#include "platform/GraphicsNotice.hpp"
#include "play/session/PlaySession.hpp"
#include "remote/ControlLink.hpp"
#include "run/AppCore.hpp"
#include "run/AppGame.hpp"

namespace dwe::app {

namespace {

// Where the game is and how it runs, for the black box.
std::string whereabouts(AppCore& core, const AppGame& game) {
  constexpr std::uint64_t Mebibyte = std::uint64_t{1} << 20;
  std::string_view mode = "title";
  std::string map = "-";
  if (const PlaySession* play = game.flow.playing()) {
    mode = play->battleSpeedMoment().fighting ? "battle" : "field";
    map = play->scene().field().terrain().mapId();
  }
  if (core.movies->playing()) {
    mode = "movie";
  }
  return std::format("map={} mode={} fps={:.0f} ram={} vram={}", map, mode,
                     game.clock.fps().framesPerSecond, platform::processMebibytes(),
                     rhi::allocatedBytes(core.shell.device()) / Mebibyte);
}

} // namespace

AppLoop::AppLoop(AppCore& core, AppGame& game) : core_{core}, game_{game} {
  control_ = std::make_unique<ControlLink>(ControlActions::Deps{.shell = core.shell,
                                                                .input = game.input.input(),
                                                                .flow = game.flow,
                                                                .newGame = *game.newGame,
                                                                .movies = *core.movies,
                                                                .overlay = game.overlay,
                                                                .tools = core.tools,
                                                                .state = state_},
                                           ControlLoads::Deps{.shell = core.shell,
                                                              .options = core.options,
                                                              .flow = game.flow,
                                                              .title = game.title->screen(),
                                                              .commands = game.input.commands(),
                                                              .clock = game.clock,
                                                              .scripts = game.input.scripts(),
                                                              .tools = core.tools,
                                                              .state = state_});
  RemoteControl* control = control_->control();
  ticks_ = std::make_unique<TickStages>(core, game, state_, control);
  const FrameLoop loop{
      .state = state_, .phases = phases_, .frameStats = frameStats_, .control = control};
  input_ = std::make_unique<FrameInput>(core, game, loop);
  output_ = std::make_unique<FrameOutput>(core, game, loop);
}

AppLoop::~AppLoop() = default;

AutotestHost& AppLoop::host() {
  return input_->pump.host();
}

std::optional<int> AppLoop::run() {
  while (state_.running) {
    if (core_.shell.device().lost()) {
      core::logError("game: the GPU stopped responding (device lost); closing without saving");
      logDiagnosis(rhi::StartFailure{.stage = rhi::StartStage::Running,
                                     .result = VK_ERROR_DEVICE_LOST,
                                     .message = "device lost while playing"});
      return DeviceLostExitCode;
    }
    if (!frame()) {
      break;
    }
  }
  return std::nullopt;
}

bool AppLoop::frame() {
  if (!input_->pump.routeFrame(control_->control() != nullptr)) {
    return false;
  }
  control_->receive();
  input_->pump.poll();
  input_->pump.type(input_->pump.handleEvents());
  input_->timing.start();
  runTicks();
  control_->afterFrame(state_.ticksRun);
  input_->dispatch.dispatch();
  present();
  return true;
}

void AppLoop::runTicks() {
  input::InputState& input = game_.input.input();
  for (int tick = 0; tick < state_.ticks; ++tick) {
    state_.tickHeld = false;
    game_.composition->modules().scheduler.tick();
    input.endTick();
    ++state_.ticksRun;
  }
  phases_.mark(FramePhases::Ticks, core_.platform->nowSeconds());
  game_.clock.step().logicTook(phases_.seconds(FramePhases::Ticks),
                               state_.ticks / state_.ticksPerTick);
}

void AppLoop::present() {
  platform::Platform& platform = *core_.platform;
  game_.composition->modules().scheduler.present();
  output_->update.update();
  phases_.mark(FramePhases::Update, platform.nowSeconds());
  output_->ui.update();
  phases_.mark(FramePhases::Ui, platform.nowSeconds());
  const bool drawn = output_->presenter.present(game_.title->loading());
  phases_.mark(FramePhases::Render, platform.nowSeconds());
  output_->pacer.afterDraw(drawn, core_.movies->playing());
  if (output_->blackBox && output_->blackBox->due(platform.nowSeconds())) {
    output_->blackBox->note(whereabouts(core_, game_));
  }
}

} // namespace dwe::app
