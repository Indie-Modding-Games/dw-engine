#include "loop/TickStages.hpp"

#include "commands/ToolCommands.hpp"
#include "net/CoopLink.hpp"
#include "net/VersusLink.hpp"
#include "routes/GameplayRoutes.hpp"
#include "run/AppCore.hpp"
#include "run/AppGame.hpp"

namespace dwe::app {

TickStages::TickStages(AppCore& core, AppGame& game, FrameState& state, RemoteControl* control)
    : menu{{.autotest = core.tools.autotest.get(),
            .control = control,
            .input = game.input.input(),
            .ui = core.ui.ui(),
            .debugUi = core.shell.debugUi(),
            .config = core.config,
            .options = core.options,
            .flow = game.flow,
            .title = *game.title,
            .overlay = game.overlay,
            .menuSounds = core.ui.menuSounds(),
            .coop = *game.coop,
            .screens = game.composition->modules().screens,
            .movies = *game.movies,
            .newGame = *game.newGame,
            .cardDuel = game.composition->gameplay().cardDuel(),
            .cardDeck = game.composition->gameplay().cardDeck(),
            .controls = game.routes.tools->controls},
           state},
      link{{.input = game.input.input(),
            .versus = *game.versus,
            .coop = *game.coop,
            .movies = *game.movies,
            .title = game.title->screen()},
           state},
      play{{.autotest = core.tools.autotest.get(),
            .input = game.input.input(),
            .ui = core.ui.ui(),
            .renderer = core.shell.renderer(),
            .flow = game.flow,
            .players = game.input.players(),
            .mouse = game.mouse,
            .settings = *game.settings,
            .touch = *core.touch,
            .menu = menu,
            .coop = *game.coop,
            .tools = core.tools},
           state} {
  game.composition->modules().scheduler.add(menu);
  game.composition->modules().scheduler.add(link);
  game.composition->modules().scheduler.add(play);
}

} // namespace dwe::app
