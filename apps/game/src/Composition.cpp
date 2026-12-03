#include "Composition.hpp"

#include <BirdTransportFeature.hpp>
#include <CommandId.hpp>
#include <dwe/session/session_system.hpp>

#include <memory>
#include <string_view>
#include <utility>

#include "SessionLifecycle.hpp"

namespace dwe::app {
namespace {

using features::bird_transport::BirdTransportDeps;
using features::bird_transport::BirdTransportFeature;

constexpr std::string_view BirdTransportName = "bird_transport";

} // namespace

std::unique_ptr<Composition> Composition::create(const CompositionDeps& deps) {
  std::unique_ptr<Composition> composition{new Composition{}};
  composition->addBirdTransport(deps);
  return composition;
}

Composition::Composition() : router_(contract::CommandNames) {}

Composition::~Composition() = default;

std::unique_ptr<session::SessionSystem> Composition::sessionLifecycle() {
  return std::make_unique<SessionLifecycle>(modules_.scheduler);
}

void Composition::addBirdTransport(const CompositionDeps& deps) {
  if (deps.birdTransport == nullptr || deps.session == nullptr) {
    modules_.report.disable(BirdTransportName, "the game has no bird transport or no session");
    return;
  }
  auto feature = BirdTransportFeature::create({
      .transport = *deps.birdTransport,
      .ui = deps.ui,
      .session = *deps.session,
      .sound = BirdTransportDeps::Sound::of(deps.sound),
      .lock = BirdTransportDeps::Lock::of(deps.storyLock),
      .species = BirdTransportDeps::Species::of(deps.species),
  });
  if (auto added = feature->addRoutes(router_); !added) {
    modules_.report.disable(BirdTransportName, added.error().message);
    return;
  }
  birdTransport_ = modules::OptionalPort<features::bird_transport::BirdTransportPort>{*feature};
  birdFeature_ = std::move(feature);
}

} // namespace dwe::app
