#include "Composition.hpp"

#include <CommandId.hpp>
#include <OptionId.hpp>
#include <dwe/core/log.hpp>
#include <dwe/session/session_system.hpp>

#include <memory>

#include "SessionLifecycle.hpp"
#include "routes/GameplayRoutes.hpp"

namespace dwe::app {

std::unique_ptr<Composition> Composition::create(const CompositionDeps& deps) {
  std::unique_ptr<Composition> composition{new Composition{deps}};
  if (auto added = composition->shared_.addRoutes(composition->router_); !added) {
    core::logError("game: the shared commands' routes: {}", added.error().message);
    return nullptr;
  }
  composition->addLinkFeatures();
  return composition;
}

Composition::Composition(const CompositionDeps& deps)
    : modules_(deps.report), router_(contract::CommandNames), options_(contract::OptionNames),
      session_(deps.ui, router_, options_, deps.report) {}

Composition::~Composition() {
  session_.end();
}

std::unique_ptr<session::SessionSystem> Composition::sessionLifecycle() {
  return std::make_unique<SessionLifecycle>(modules_.scheduler);
}

// The co-op, online, versus and battle routes, each on its null port until the run binds the part
// behind it: a run without co-op or versus routes their commands to nothing.
void Composition::addLinkFeatures() {
  gameplay_ = std::make_unique<GameplayRoutes>();
  battleBag_ = modules::OptionalPort<BattleBagPort>{gameplay_->battleBag()};
  if (auto added = gameplay_->addTo(router_); !added) {
    modules_.report.add(modules::Reference::OptionalFeature, "gameplay", added.error().message);
  }
}

} // namespace dwe::app
