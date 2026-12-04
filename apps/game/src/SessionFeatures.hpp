#pragma once

#include <BirdTransportPort.hpp>
#include <CommandRouter.hpp>
#include <LoadReport.hpp>
#include <OptionalPort.hpp>
#include <dwe/core/error.hpp>

#include <functional>
#include <memory>
#include <string_view>
#include <vector>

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
class StoryLock;
} // namespace dwe::session

namespace dwe::ui {
class Ui;
} // namespace dwe::ui

namespace dwe::app {

// What the features that live as long as one game are built from: the game's session and the
// providers of the optional ones, which a nullptr leaves out (their null object stands in and the
// load report says why).
struct SessionDeps {
  const session::GameSession& session;
  session::BirdTransport* birdTransport = nullptr;
  game::story::SoundPort* sound = nullptr;
  const session::StoryLock* storyLock = nullptr;
  const assets::DigimonTable* species = nullptr;
};

// The features and controllers of one game on the app's composition root: start builds them and
// adds their routes, end takes the routes out and leaves the ports on their null objects before
// that game goes away. A new game starts them again. The options that apply only while no game
// runs (the title's) are out of the option router for as long as one does.
class SessionFeatures {
public:
  SessionFeatures(ui::Ui& ui, routing::CommandRouter& router, routing::CommandRouter& options,
                  modules::LoadReport& report);
  ~SessionFeatures();
  SessionFeatures(const SessionFeatures&) = delete;
  SessionFeatures& operator=(const SessionFeatures&) = delete;
  SessionFeatures(SessionFeatures&&) = delete;
  SessionFeatures& operator=(SessionFeatures&&) = delete;

  void start(const SessionDeps& deps);
  void end();

  // Adds the routes of a controller the game owns; end takes them out.
  template <routing::RouteController C>
  core::Result<void> add(C& controller) {
    owners_.push_back(C::Name);
    return router_->add(controller);
  }
  // Adds the option routes of a controller the game owns; end takes them out.
  template <routing::RouteController C>
  core::Result<void> addOptions(C& controller) {
    optionOwners_.push_back(C::Name);
    return options_->add(controller);
  }
  // Adds the option routes of a controller that applies them while no game runs: start takes them
  // out, end puts them back.
  template <routing::RouteController C>
  core::Result<void> addIdleOptions(C& controller) {
    idle_.push_back({.owner = C::Name, .add = [&controller](routing::CommandRouter& options) {
                       return options.add(controller);
                     }});
    return idleIn_ ? options_->add(controller) : core::Result<void>{};
  }

  [[nodiscard]] features::bird_transport::BirdTransportPort& birdTransport() {
    return birdTransport_.get();
  }

private:
  struct IdleOptions {
    std::string_view owner;
    std::function<core::Result<void>(routing::CommandRouter&)> add;
  };

  void addBirdTransport(const SessionDeps& deps);
  void takeOutIdleOptions();
  void putBackIdleOptions();

  ui::Ui* ui_;
  routing::CommandRouter* router_;
  routing::CommandRouter* options_;
  modules::LoadReport* report_;
  std::vector<std::string_view> owners_;
  std::vector<std::string_view> optionOwners_;
  std::vector<IdleOptions> idle_;
  bool idleIn_ = true;
  std::unique_ptr<features::bird_transport::BirdTransportFeature> birdFeature_;
  modules::OptionalPort<features::bird_transport::BirdTransportPort> birdTransport_;
};

} // namespace dwe::app
