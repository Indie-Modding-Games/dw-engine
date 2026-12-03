#pragma once

#include <BirdTransportPort.hpp>
#include <CommandRouter.hpp>
#include <DynamicRegistry.hpp>
#include <EventBus.hpp>
#include <LoadReport.hpp>
#include <OptionalPort.hpp>
#include <ScreenStack.hpp>
#include <TickScheduler.hpp>

#include <memory>

namespace dwe::assets {
struct DigimonTable;
} // namespace dwe::assets

namespace dwe::features::bird_transport {
class BirdTransportFeature;
} // namespace dwe::features::bird_transport

namespace dwe::game::story {
class SoundPort;
} // namespace dwe::game::story

namespace dwe::session {
class BirdTransport;
class GameSession;
class SessionSystem;
class StoryLock;
} // namespace dwe::session

namespace dwe::ui {
class Ui;
} // namespace dwe::ui

namespace dwe::app {

// What the composition root builds the features from: the UI, and the providers of the optional
// features, which a nullptr leaves out (their null object stands in and the load report says why).
struct CompositionDeps {
  ui::Ui& ui;
  const session::GameSession* session = nullptr;
  session::BirdTransport* birdTransport = nullptr;
  game::story::SoundPort* sound = nullptr;
  const session::StoryLock* storyLock = nullptr;
  const assets::DigimonTable* species = nullptr;
};

// The engine's pieces the features and the game's flows share.
struct CompositionModules {
  modules::EventBus events;
  modules::TickScheduler scheduler{events};
  modules::ScreenStack screens;
  modules::DynamicRegistry registry;
  modules::LoadReport report;
};

// The composition root (plan D1, apps/docs/architecture/composition.md): builds each feature once
// with XFeature::create(XDeps), adds its controller's routes to the command router and gives the
// game its ports. The ticks call the features directly; nothing is looked up by type.
class Composition {
public:
  [[nodiscard]] static std::unique_ptr<Composition> create(const CompositionDeps& deps);
  ~Composition();
  Composition(const Composition&) = delete;
  Composition& operator=(const Composition&) = delete;
  Composition(Composition&&) = delete;
  Composition& operator=(Composition&&) = delete;

  [[nodiscard]] routing::CommandRouter& router() { return router_; }
  [[nodiscard]] CompositionModules& modules() { return modules_; }
  [[nodiscard]] features::bird_transport::BirdTransportPort& birdTransport() {
    return birdTransport_.get();
  }
  // The features' lifecycle for the session's systems (SessionLifecycle).
  [[nodiscard]] std::unique_ptr<session::SessionSystem> sessionLifecycle();

private:
  Composition();
  void addBirdTransport(const CompositionDeps& deps);

  CompositionModules modules_;
  routing::CommandRouter router_;
  std::unique_ptr<features::bird_transport::BirdTransportFeature> birdFeature_;
  modules::OptionalPort<features::bird_transport::BirdTransportPort> birdTransport_;
};

} // namespace dwe::app
