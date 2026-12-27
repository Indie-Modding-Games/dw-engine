#include "loop/FrameStages.hpp"

#include "commands/ToolCommands.hpp"
#include "core/settings/SettingsApply.hpp"
#include "platform/TouchControls.hpp"
#include "routes/GameplayRoutes.hpp"
#include "run/AppCore.hpp"
#include "run/AppGame.hpp"

namespace dwe::app {

namespace {

EventPump::Deps pumpDeps(AppCore& core, AppGame& game, const FrameLoop& loop) {
  PlatformShell& shell = core.shell;
  return {.platform = *core.platform,
          .shell = shell,
          .ui = core.ui.ui(),
          .input = game.input.input(),
          .scripts = game.input.scripts(),
          .partnerStatus = game.input.partnerStatus(),
          .frameStats = loop.frameStats,
          .options = core.options,
          .autotest = core.tools.autotest.get(),
          .touch = *core.touch,
          .flow = game.flow,
          .mouse = game.mouse,
          .settings = *game.settings,
          .newGame = *game.newGame,
          .versus = *game.versus,
          .coop = *game.coop,
          .title = game.title->screen(),
          .router = game.composition->router(),
          .cardDeck = game.composition->gameplay().cardDeck(),
          .controls = game.routes.tools->controls};
}

CommandDispatch::Deps dispatchDeps(AppCore& core, AppGame& game) {
  return {.ui = core.ui.ui(),
          .router = game.composition->router(),
          .options = game.composition->options(),
          .flow = game.flow,
          .title = *game.title,
          .quit = game.composition->shared().quit};
}

FrameUpdate::Deps updateDeps(AppCore& core, AppGame& game, const FrameLoop& loop) {
  return {.shell = core.shell,
          .launcherRun = core.launcherRun,
          .ui = core.ui,
          .fade = core.figures.fade(),
          .flow = game.flow,
          .title = game.title->screen(),
          .newGame = *game.newGame,
          .movies = *game.movies,
          .starts = *game.starts,
          .coop = *game.coop,
          .versus = *game.versus,
          .settings = *game.settings,
          .cardDuel = *game.composition->gameplay().cardDuel(),
          .tableSound = *game.routes.tableSound,
          .commands = game.input.commands(),
          .frameStats = loop.frameStats,
          .clock = game.clock,
          .autotest = core.tools.autotest.get(),
          .control = loop.control,
          .events = game.composition->modules().events};
}

FramePresenter::Deps presenterDeps(AppCore& core, AppGame& game) {
  return {.platform = *core.platform,
          .shell = core.shell,
          .files = core.shell.content().files(),
          .input = game.input.input(),
          .scripts = game.input.scripts(),
          .ui = core.ui.ui(),
          .flow = game.flow,
          .movies = *core.movies,
          .newGame = *game.newGame,
          .versus = *game.versus,
          .graphics = game.settings->graphics(),
          .figures = core.figures,
          .overlay = game.overlay,
          .touch = *core.touch,
          .clock = game.clock};
}

} // namespace

FrameInput::FrameInput(AppCore& core, AppGame& game, const FrameLoop& loop)
    : phone{game.flow, game.input.scripts(), core.touch->safeArea},
      pump{pumpDeps(core, game, loop), loop.state}, timing{{.platform = *core.platform,
                                                            .sound = *core.sound,
                                                            .flow = game.flow,
                                                            .coop = *game.coop,
                                                            .settings = *game.settings,
                                                            .clock = game.clock,
                                                            .phases = loop.phases,
                                                            .frameStats = loop.frameStats,
                                                            .autotest = core.tools.autotest.get(),
                                                            .control = loop.control},
                                                           loop.state},
      dispatch{dispatchDeps(core, game), loop.state} {}

FrameOutput::FrameOutput(AppCore& core, AppGame& game, const FrameLoop& loop)
    : update{updateDeps(core, game, loop), loop.state}, ui{{.platform = *core.platform,
                                                            .shell = core.shell,
                                                            .options = core.options,
                                                            .ui = core.ui,
                                                            .flow = game.flow,
                                                            .console = game.console,
                                                            .settings = *game.settings,
                                                            .movies = *game.movies,
                                                            .starts = *game.starts,
                                                            .touch = *core.touch,
                                                            .logTail = core.logTail,
                                                            .config = core.config,
                                                            .scripts = game.input.scripts(),
                                                            .files = core.shell.content().files(),
                                                            .coop = *game.coop,
                                                            .input = game.input.input()},
                                                           loop.state},
      presenter{presenterDeps(core, game), loop.state},
      pacer{{.platform = *core.platform,
             .shell = core.shell,
             .ui = core.ui.ui(),
             .config = core.config,
             .graphicsStart = *core.graphicsStart,
             .graphics = game.settings->graphics(),
             .flow = game.flow,
             .title = *game.title,
             .starts = *game.starts,
             .control = loop.control},
            loop.state} {}

} // namespace dwe::app
