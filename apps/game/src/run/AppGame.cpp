#include "run/AppGame.hpp"

#include <CoreLog.hpp>
#include <Ruleset.hpp>

#include "battle/PlayBattleOrders.hpp"
#include "card_duel/CardDuelHub.hpp"
#include "card_duel/CardDuelScreen.hpp"
#include "card_duel/CardTableSound.hpp"
#include "commands/ToolCommands.hpp"
#include "core/settings/DisplayApply.hpp"
#include "core/settings/OptionContents.hpp"
#include "core/settings/SettingsApply.hpp"
#include "flow/GameStarts.hpp"
#include "flow/MovieFlow.hpp"
#include "flow/NewGameFlow.hpp"
#include "flow/TitleController.hpp"
#include "net/CoopLink.hpp"
#include "net/VersusLink.hpp"
#include "platform/TouchControls.hpp"
#include "routes/GameplayRoutes.hpp"
#include "run/AppCore.hpp"
#include "save_indicator.hpp"
#include "touch_hud/TouchOptions.hpp"
#include "versus/VersusFeature.hpp"

namespace dwe::app {

namespace {

PlayFlow::Starter starterOf(AppCore& core, const game::modes::ModeCatalog& modes,
                            Composition* composition) {
  return [&core, &modes, composition](const PlayStart& start) {
    PlatformShell& shell = core.shell;
    return PlaySession::create({.options = &core.options,
                                .keepsSaves = !core.tools.autotest,
                                .files = &shell.content().files(),
                                .device = &shell.device(),
                                .renderer = &shell.renderer(),
                                .ui = &core.ui.ui(),
                                .sound = &*core.sound,
                                .debugUi = &shell.debugUi(),
                                .userSettings = &core.config.settings,
                                .settingsFile = core.config.file,
                                .modes = &modes,
                                .composition = composition,
                                .upscaleCache = core.graphicsStart->upscaleCache(),
                                .drawnClips = core.drawnClips,
                                .returnsToLauncher = core.launcherRun},
                               start);
  };
}

void buildLinks(AppGame& game, AppCore& core) {
  ui::Ui& ui = core.ui.ui();
  const assets::VirtualFileSystem& files = core.shell.content().files();
  auto versus = VersusFeature::create({.files = files,
                                       .options = core.options,
                                       .keepsSaves = !core.tools.autotest,
                                       .ui = ui,
                                       .renderer = &core.shell.renderer(),
                                       .audio = &*core.sound,
                                       .drawnClips = core.drawnClips});
  game.coop = CoopLink::create({
      .platform = *core.platform,
      .files = files,
      .options = core.options,
      .config = core.config,
      .ui = ui,
      .flow = game.flow,
      .players = game.input.players(),
      .scripts = game.input.scripts(),
      .title = game.title->screen(),
      .versus = versus->screen(),
      .fade = core.figures.fade(),
      .modes = game.modes,
      .start = [&game](const PlayStart& start) { game.starts->start(start); },
  });
  game.versus = std::make_unique<VersusLink>(VersusLink::Deps{.platform = *core.platform,
                                                              .config = core.config,
                                                              .flow = game.flow,
                                                              .title = game.title->screen(),
                                                              .coop = *game.coop},
                                             std::move(versus));
  game.composition->gameplay().bind({.coopLobby = &game.coop->rooms(),
                                     .onlineRooms = &game.coop->rooms(),
                                     .coopPlay = &game.coop->playSync(),
                                     .versus = game.versus.get()});
  game.composition->gameplay().bindBattle(std::make_unique<PlayBattleOrders>(game.flow),
                                          &game.coop->watchedBattle());
}

void buildFlows(AppGame& game, AppCore& core) {
  PlatformShell& shell = core.shell;
  modules::ScreenStack& screens = game.composition->modules().screens;
  game.movies = std::make_unique<MovieFlow>(MovieFlow::Deps{.player = *core.movies,
                                                            .files = shell.content().files(),
                                                            .settings = core.config.settings,
                                                            .flow = game.flow,
                                                            .title = game.title->screen(),
                                                            .screens = screens});
  game.newGame = std::make_unique<NewGameFlow>(
      NewGameFlow::Deps{.renderer = shell.renderer(),
                        .ui = core.ui.ui(),
                        .sound = *core.sound,
                        .files = shell.content().files(),
                        .options = core.options,
                        .settings = core.config.settings,
                        .graphics = game.settings->graphics(),
                        .upscaleCache = core.graphicsStart->upscaleCache(),
                        .screens = screens,
                        .autotest = core.tools.autotest.get()});
  game.starts = std::make_unique<GameStarts>(GameStarts::Deps{.flow = game.flow,
                                                              .title = game.title->screen(),
                                                              .movies = *game.movies,
                                                              .newGame = *game.newGame,
                                                              .clock = game.clock,
                                                              .commands = game.input.commands(),
                                                              .autotest = core.tools.autotest.get(),
                                                              .coop = *game.coop,
                                                              .modes = game.modes,
                                                              .ui = core.ui.ui()});
}

std::expected<void, int> publish(AppGame& game, AppCore& core) {
  ui::Ui& ui = core.ui.ui();
  core.graphicsStart->publish(ui, game.settings->graphics());
  // The title's pictures, smoothed with the texture filter «upscaled», keep what the upscaler made
  // where the models' textures do.
  ui.setUpscaleCache(core.graphicsStart->upscaleCache());
  const Autotest* autotest = core.tools.autotest.get();
  game.settings->publish(autotest != nullptr ? std::optional{autotest->walksWithMouse()}
                                             : std::optional<bool>{});
  game.display->publish();
  game.routes.touchOptions->publish();
  ui.setSetting(SaveIndicatorFigureSetting, core.figures.saveFigureLoaded());
  return core.ui.finish({.platform = *core.platform,
                         .stage = uiStage(core.shell),
                         .options = core.options,
                         .config = core.config,
                         .sound = *core.sound,
                         .autotest = autotest});
}

// The options' routes for the whole run, and the title's toggles while no game runs.
core::Result<void> addOptionRoutes(AppGame& game, AppCore& core) {
  routing::CommandRouter& options = game.composition->options();
  if (auto added = game.settings->addRoutes(options, game.composition->session()); !added) {
    return added;
  }
  if (auto added = options.add(game.display->options()); !added) {
    return added;
  }
  if (auto added = options.add(*game.routes.touchOptions); !added) {
    return added;
  }
  return options.add(core.ui.addons());
}

// The title's and the display's routes, and their sides of the shared commands, for the whole run.
core::Result<void> addAppRoutes(AppGame& game) {
  SharedCommands& shared = game.composition->shared();
  shared.dialog.targets().add(*game.routes.title, DialogAnswerOrder::Title);
  shared.menu.targets().add(*game.display, MenuButtonOrder::Display);
  shared.story.targets().add(*game.newGame, StoryOrder::Interview);
  if (auto added = game.composition->router().add(*game.routes.title); !added) {
    return added;
  }
  if (auto added = game.routes.tools->addRoutes(game.composition->router()); !added) {
    return added;
  }
  if (auto added = game.composition->router().add(*game.routes.cardHub); !added) {
    return added;
  }
  if (auto added = game.composition->router().add(game.routes.tableSound->cards); !added) {
    return added;
  }
  return game.composition->router().add(*game.display);
}

} // namespace

AppGame::AppGame(AppCore& core)
    : modes{game::modes::ModeCatalog::load(core.shell.content().files())},
      composition{Composition::create({.ui = core.ui.ui(), .report = core.shell.loadReport()})},
      flow{starterOf(core, modes, composition.get())}, clock{*core.platform} {}

AppGame::~AppGame() {
  if (composition == nullptr) {
    return;
  }
  composition->gameplay().bind({});
  composition->gameplay().bindBattle(nullptr, nullptr);
  if (routes.title) {
    composition->shared().dialog.targets().remove(*routes.title);
  }
  if (display) {
    composition->shared().menu.targets().remove(*display);
  }
  if (newGame) {
    composition->shared().story.targets().remove(*newGame);
  }
}

std::expected<std::unique_ptr<AppGame>, int> AppGame::create(AppCore& core) {
  auto game = std::make_unique<AppGame>(core);
  if (game->composition == nullptr) {
    return std::unexpected{1};
  }
  if (auto opened = game->input.open(core.touch->hud.available(), core.shell.texts()); !opened) {
    return std::unexpected{opened.error()};
  }
  game->console.bind(game->input.scripts());
  game->overlay.bind(game->input.scripts());
  game->title = std::make_unique<TitleFlow>(TitleFlow::Deps{.files = core.shell.content().files(),
                                                            .options = core.options,
                                                            .config = core.config,
                                                            .ui = core.ui.ui(),
                                                            .modes = game->modes,
                                                            .autotest = core.tools.autotest.get()});
  buildLinks(*game, core);
  game->settings = std::make_unique<SettingsApply>(SettingsApply::Deps{.config = core.config,
                                                                       .ui = core.ui.ui(),
                                                                       .flow = game->flow,
                                                                       .lobby = game->coop->lobby(),
                                                                       .mouse = game->mouse,
                                                                       .sound = *core.sound},
                                                   core.graphicsStart->options());
  publishOptionContents(core.ui.ui(), core.shell.content().files());
  game->display = std::make_unique<DisplayApply>(core.config, core.shell, core.ui);
  buildFlows(*game, core);
  game->routes.title = std::make_unique<TitleController>(TitleController::Deps{
      .title = *game->title,
      .play = game->flow,
      .coop = *game->coop,
      .starts = *game->starts,
      .figures = core.figures,
  });
  game->routes.tools = std::make_unique<ToolCommands>(ToolCommands{
      .dsPanel =
          DsPanelController{{.ui = core.ui.ui(), .input = game->input.input(), .flow = game->flow}},
      .devMenuLine = DevMenuLineController{{.scripts = game->input.scripts(), .flow = game->flow}},
      .addonReload = UiAddonReloadController{core.ui},
      .touchLayout =
          TouchLayoutController{
              {.ui = core.ui.ui(), .hud = core.touch->hud, .config = core.config}},
      .tamerLook = TamerLookController{{.ui = core.ui.ui(),
                                        .files = core.shell.content().files(),
                                        .flow = game->flow,
                                        .newGameLook = game->newGame->look()}},
      .controls =
          ControlsController{
              {.ui = core.ui.ui(), .input = game->input.input(), .config = core.config}},
  });
  game->routes.touchOptions = std::make_unique<TouchOptions>(
      TouchOptions::Deps{.ui = core.ui.ui(), .hud = core.touch->hud, .config = core.config});
  game->composition->gameplay().cardDuel()->keepIn(&core.config, core.figures.duelActors());
  game->routes.tableSound =
      std::make_unique<CardTableSound>(*core.sound, core.shell.content().files());
  game->routes.cardHub = std::make_unique<CardDuelHub>(CardDuelHubDeps{
      .ui = core.ui.ui(),
      .files = core.shell.content().files(),
      .screen = *game->composition->gameplay().cardDuel(),
      .builder = *game->composition->gameplay().cardDeck(),
      .ruleset = std::string{ruleset::OriginalRuleset},
      .seed = core.options.seed,
      .decksFile = core.config.file.transform([](const std::filesystem::path& file) {
        return file.parent_path() / "card_decks.yaml";
      })});
  game->routes.cardHub->publish();
  if (auto added = addAppRoutes(*game).and_then([&] { return addOptionRoutes(*game, core); });
      !added) {
    core::logError("game: the app's routes: {}", added.error().message);
    return std::unexpected{1};
  }
  if (auto published = publish(*game, core); !published) {
    return std::unexpected{published.error()};
  }
  return game;
}

} // namespace dwe::app
