#include "Composition.hpp"

#include <CommandId.hpp>
#include <dwe/core/log.hpp>
#include <dwe/session/session_system.hpp>

#include <memory>

#include "SessionLifecycle.hpp"

namespace dwe::app {

std::unique_ptr<Composition> Composition::create(const CompositionDeps& deps) {
  std::unique_ptr<Composition> composition{new Composition{deps.ui}};
  if (auto added = composition->shared_.addRoutes(composition->router_); !added) {
    core::logError("game: the shared commands' routes: {}", added.error().message);
    return nullptr;
  }
  composition->addLinkFeatures();
  return composition;
}

Composition::Composition(ui::Ui& ui)
    : router_(contract::CommandNames), session_(ui, router_, modules_.report) {}

Composition::~Composition() {
  session_.end();
}

std::unique_ptr<session::SessionSystem> Composition::sessionLifecycle() {
  return std::make_unique<SessionLifecycle>(modules_.scheduler);
}

// The co-op, versus and online features (CoopLobbyController, OnlineRoomsController,
// VersusController, CoopPlayController, BattleController) are registered here, on OptionalPorts
// with their null objects; the co-op slice fills this spot.
void Composition::addLinkFeatures() {}

} // namespace dwe::app
