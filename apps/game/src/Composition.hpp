#pragma once

#include <CommandRouter.hpp>
#include <DynamicRegistry.hpp>
#include <EventBus.hpp>
#include <LoadReport.hpp>
#include <OptionalPort.hpp>
#include <ScreenStack.hpp>
#include <TickScheduler.hpp>

#include <memory>

#include "SessionFeatures.hpp"
#include "battle/BattleBagPort.hpp"
#include "commands/SharedCommands.hpp"

namespace dwe::session {
class SessionSystem;
} // namespace dwe::session

namespace dwe::ui {
class Ui;
} // namespace dwe::ui

namespace dwe::app {

class GameplayRoutes;

// What the composition root builds the app's features from.
struct CompositionDeps {
  ui::Ui& ui;
  // The run's load report (D11), which the content mount started: the features note there what
  // they leave out.
  modules::LoadReport& report;
};

// The engine's pieces the features and the game's flows share.
struct CompositionModules {
  explicit CompositionModules(modules::LoadReport& loadReport) : report(loadReport) {}

  modules::EventBus events;
  modules::TickScheduler scheduler{events};
  modules::ScreenStack screens;
  modules::DynamicRegistry registry;
  modules::LoadReport& report;
};

// The app's single composition root (plan D1, apps/docs/architecture/composition.md), built once
// per run: builds each feature with XFeature::create(XDeps), adds its controller's routes to the
// command router (and its options' to the option router) and gives the game its ports. The features
// of one game start and end with it (session()). The ticks call the features directly; nothing is
// looked up by type.
class Composition {
public:
  [[nodiscard]] static std::unique_ptr<Composition> create(const CompositionDeps& deps);
  ~Composition();
  Composition(const Composition&) = delete;
  Composition& operator=(const Composition&) = delete;
  Composition(Composition&&) = delete;
  Composition& operator=(Composition&&) = delete;

  [[nodiscard]] routing::CommandRouter& router() { return router_; }
  // The options' router (contract::OptionNames): each option of the options pages to its one
  // handler, in a game and out of one.
  [[nodiscard]] routing::CommandRouter& options() { return options_; }
  [[nodiscard]] CompositionModules& modules() { return modules_; }
  [[nodiscard]] SessionFeatures& session() { return session_; }
  // The commands several screens answer (dialog_answer, open_menu, quit) and their targets.
  [[nodiscard]] SharedCommands& shared() { return shared_; }
  // The co-op, online, versus and battle routes, whose ports the run binds (AppGame).
  [[nodiscard]] GameplayRoutes& gameplay() { return *gameplay_; }
  // The battles' side of the bag_use route; the null object until the battles bind theirs.
  [[nodiscard]] const modules::OptionalPort<BattleBagPort>& battleBag() const { return battleBag_; }
  // The features' lifecycle for the session's systems (SessionLifecycle).
  [[nodiscard]] std::unique_ptr<session::SessionSystem> sessionLifecycle();

private:
  explicit Composition(const CompositionDeps& deps);
  void addLinkFeatures();

  CompositionModules modules_;
  routing::CommandRouter router_;
  routing::CommandRouter options_;
  SessionFeatures session_;
  std::unique_ptr<GameplayRoutes> gameplay_;
  modules::OptionalPort<BattleBagPort> battleBag_;
  SharedCommands shared_{modules_.screens};
};

} // namespace dwe::app
