#pragma once

#include <BirdTransportPort.hpp>
#include <CommandRouter.hpp>
#include <LoadReport.hpp>
#include <OptionalPort.hpp>
#include <dwe/core/error.hpp>

#include <algorithm>
#include <memory>
#include <string_view>
#include <vector>

#include "core/ui/ScreenRoutes.hpp"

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
// that game goes away. A new game starts them again.
class SessionFeatures {
public:
  SessionFeatures(ui::Ui& ui, routing::CommandRouter& router, modules::LoadReport& report);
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

  // Adds the routes of screens that add their own (addRoutes(router)); end takes them out.
  template <class... Screens>
  core::Result<void> addScreens(Screens&... screens) {
    const std::vector<std::string_view> before = router_->owners();
    core::Result<void> added = addScreenRoutes(*router_, screens...);
    for (const std::string_view owner : router_->owners()) {
      if (std::ranges::find(before, owner) == before.end()) {
        owners_.push_back(owner);
      }
    }
    return added;
  }

  [[nodiscard]] features::bird_transport::BirdTransportPort& birdTransport() {
    return birdTransport_.get();
  }

private:
  void addBirdTransport(const SessionDeps& deps);

  ui::Ui* ui_;
  routing::CommandRouter* router_;
  modules::LoadReport* report_;
  std::vector<std::string_view> owners_;
  std::unique_ptr<features::bird_transport::BirdTransportFeature> birdFeature_;
  modules::OptionalPort<features::bird_transport::BirdTransportPort> birdTransport_;
};

} // namespace dwe::app
