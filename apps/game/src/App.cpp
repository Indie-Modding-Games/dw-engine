#include "App.hpp"

#include <CoreLog.hpp>
#include <RhiValidationLog.hpp>

#include <memory>
#include <optional>

#include "autotest/Autotest.hpp"
#include "flow/GameStarts.hpp"
#include "flow/NewGameFlow.hpp"
#include "loop/AppLoop.hpp"
#include "net/CoopLink.hpp"
#include "net/VersusLink.hpp"
#include "run/AppCore.hpp"
#include "run/AppGame.hpp"

namespace dwe::app {

namespace {

// An autotest's teardown before the run is judged, so what it reports (leaks, objects destroyed
// in use) counts: the scene and the UI release their textures into the renderer before it, and
// the device goes last.
int judge(AppCore& core, AppGame& game, AppLoop& loop) {
  Autotest& autotest = *core.tools.autotest;
  autotest.summarize(loop.host());
  const std::shared_ptr<const rhi::ValidationLog> validation = core.shell.device().validation();
  game.input.commands().drop(&autotest);
  // A route that ends during the opening's questions leaves their scene up.
  game.newGame->reset();
  game.versus->screen().shutDown();
  game.flow.toTitle();
  game.input.closeScripts();
  core.ui.close();
  core.figures.closeFigures();
  core.figures.closeFade();
  core.movies->close();
  core.shell.close();
  const int verdict =
      autotest.verdict(validation ? std::optional{validation->messages()} : std::nullopt);
  core.tools.routeSaves.clear();
  return verdict;
}

int finish(AppCore& core, AppGame& game, AppLoop& loop) {
  core.shell.device().waitIdle();
  // Leaves the room at once: the others do not wait on the transport's keep-alive.
  game.coop->shutDown();
  if (!core.tools.autotest) {
    return EXIT_SUCCESS;
  }
  return judge(core, game, loop);
}

int playApp(AppCore& core) {
  auto game = AppGame::create(core);
  if (!game) {
    return game.error();
  }
  if (auto first = (*game)->starts->first(core.options); !first) {
    core::logError("game: {}", first.error().message);
    return EXIT_FAILURE;
  }
  // Building the first scene is not game time.
  (*game)->clock.restart();
  AppLoop loop{core, **game};
  if (const auto lost = loop.run()) {
    return *lost;
  }
  return finish(core, **game, loop);
}

} // namespace

int App::run(const Options& requested) {
  AppCore core{requested};
  if (auto opened = core.open(); !opened) {
    core.exitCode = opened.error();
    return core.exitCode;
  }
  core.exitCode = playApp(core);
  return core.exitCode;
}

} // namespace dwe::app
