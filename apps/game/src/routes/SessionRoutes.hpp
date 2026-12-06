#pragma once

#include <CommandRouter.hpp>
#include <CoreError.hpp>
#include <LoadReport.hpp>

#include <functional>
#include <string_view>
#include <vector>

namespace dwe::app {

// The routes one game adds to the command and option routers, taken out again when it ends, and
// the option routes that apply only while no game runs, out for as long as one does.
class SessionRoutes {
public:
  SessionRoutes(routing::CommandRouter& router, routing::CommandRouter& options)
      : router_(&router), options_(&options) {}

  template <routing::RouteController C>
  core::Result<void> add(C& controller) {
    owners_.push_back(C::Name);
    return router_->add(controller);
  }
  template <routing::RouteController C>
  core::Result<void> addOptions(C& controller) {
    optionOwners_.push_back(C::Name);
    return options_->add(controller);
  }
  template <routing::RouteController C>
  core::Result<void> addIdleOptions(C& controller) {
    idle_.push_back({.owner = C::Name, .add = [&controller](routing::CommandRouter& options) {
                       return options.add(controller);
                     }});
    return idleIn_ ? options_->add(controller) : core::Result<void>{};
  }

  // Routes `owner` adds to router() itself; removeOwned takes them out.
  void own(std::string_view owner) { owners_.push_back(owner); }
  [[nodiscard]] routing::CommandRouter& router() { return *router_; }
  // Takes out the routes the game added.
  void removeOwned();
  void takeOutIdleOptions();
  // Puts the idle options back; what fails goes to `report`.
  void putBackIdleOptions(modules::LoadReport& report);

private:
  struct IdleOptions {
    std::string_view owner;
    std::function<core::Result<void>(routing::CommandRouter&)> add;
  };

  routing::CommandRouter* router_;
  routing::CommandRouter* options_;
  std::vector<std::string_view> owners_;
  std::vector<std::string_view> optionOwners_;
  std::vector<IdleOptions> idle_;
  bool idleIn_ = true;
};

} // namespace dwe::app
