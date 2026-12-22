#include "Composition.hpp"

#include <CommandId.hpp>
#include <CoreLog.hpp>
#include <OptionId.hpp>

#include <memory>

#include "routes/GameplayRoutes.hpp"

namespace dwe::app {

std::unique_ptr<Composition> Composition::create(const CompositionDeps& deps) {
  std::unique_ptr<Composition> composition{new Composition{deps}};
  if (auto added = composition->shared_.addRoutes(composition->router_); !added) {
    core::logError("game: the shared commands' routes: {}", added.error().message);
    return nullptr;
  }
  // The co-op, online, versus and battle routes, each on its null port until the run binds the part
  // behind it: a run without co-op or versus routes their commands to nothing. The card duel's
  // screen is there too.
  composition->gameplay_ = std::make_unique<GameplayRoutes>(&deps.ui);
  composition->battleBag_ =
      modules::OptionalPort<BattleBagPort>{composition->gameplay_->battleBag()};
  if (auto added = composition->gameplay_->addTo(composition->router_); !added) {
    composition->modules_.report.add(modules::Reference::OptionalFeature, "gameplay",
                                     added.error().message);
  }
  return composition;
}

Composition::Composition(const CompositionDeps& deps)
    : modules_(deps.report), router_(contract::CommandNames), options_(contract::OptionNames),
      session_(deps.ui, router_, options_, deps.report) {}

Composition::~Composition() {
  session_.end();
}

} // namespace dwe::app
