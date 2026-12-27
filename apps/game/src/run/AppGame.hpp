#pragma once

#include <ModeCatalog.hpp>
#include <MouseSteering.hpp>

#include <expected>
#include <memory>

#include "Composition.hpp"
#include "core/console/ConsoleCommands.hpp"
#include "core/input/InputShell.hpp"
#include "debug/MapOverlay.hpp"
#include "flow/PlayFlow.hpp"
#include "flow/TitleFlow.hpp"
#include "loop/FrameClock.hpp"

namespace dwe::app {

class CardDuelHub;
struct CardTableSound;
class CoopLink;
class DisplayApply;
class GameStarts;
class MovieFlow;
class NewGameFlow;
class SettingsApply;
class TitleController;
struct ToolCommands;
class TouchOptions;
class VersusLink;
struct AppCore;

// The controllers the app routes for the whole run, and what the card tables they open sound like.
struct AppRoutes {
  std::unique_ptr<TitleController> title;
  std::unique_ptr<ToolCommands> tools;
  std::unique_ptr<TouchOptions> touchOptions;
  // The card mode's hub (--mode cards).
  std::unique_ptr<CardDuelHub> cardHub;
  std::unique_ptr<CardTableSound> tableSound;
};

// The game a run plays once its core is open: the input and the scripts, the title, the game's
// flow, the co-op and the versus links, the options, the movies, the opening's questions and the
// starts between them.
struct AppGame {
  [[nodiscard]] static std::expected<std::unique_ptr<AppGame>, int> create(AppCore& core);
  explicit AppGame(AppCore& core);
  ~AppGame();

  InputShell input;
  MouseSteering mouse;
  ConsoleCommands console;
  MapOverlay overlay;
  game::modes::ModeCatalog modes;
  std::unique_ptr<Composition> composition;
  PlayFlow flow;
  FrameClock clock;
  std::unique_ptr<TitleFlow> title;
  std::unique_ptr<CoopLink> coop;
  std::unique_ptr<VersusLink> versus;
  std::unique_ptr<SettingsApply> settings;
  std::unique_ptr<DisplayApply> display;
  std::unique_ptr<MovieFlow> movies;
  std::unique_ptr<NewGameFlow> newGame;
  std::unique_ptr<GameStarts> starts;
  AppRoutes routes;
};

} // namespace dwe::app
