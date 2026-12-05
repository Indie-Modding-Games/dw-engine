#include "SessionFeatures.hpp"

#include <BirdTransportFeature.hpp>

#include <utility>

namespace dwe::app {
namespace {

using features::bird_transport::BirdTransportDeps;
using features::bird_transport::BirdTransportFeature;

constexpr std::string_view BirdTransportName = "bird_transport";

} // namespace

SessionFeatures::SessionFeatures(ui::Ui& ui, routing::CommandRouter& router,
                                 routing::CommandRouter& options, modules::LoadReport& report)
    : ui_(&ui), report_(&report), routes_(router, options) {}

SessionFeatures::~SessionFeatures() = default;

void SessionFeatures::start(const SessionDeps& deps) {
  end();
  routes_.takeOutIdleOptions();
  addBirdTransport(deps);
}

void SessionFeatures::end() {
  routes_.removeOwned();
  birdTransport_ = {};
  birdFeature_.reset();
  routes_.putBackIdleOptions(*report_);
}

void SessionFeatures::addBirdTransport(const SessionDeps& deps) {
  if (deps.birdTransport == nullptr) {
    report_->add(modules::Reference::OptionalFeature, BirdTransportName,
                 "the game has no bird transport");
    return;
  }
  auto feature = BirdTransportFeature::create({
      .transport = *deps.birdTransport,
      .ui = *ui_,
      .session = deps.session,
      .sound = BirdTransportDeps::Sound::of(deps.sound),
      .lock = BirdTransportDeps::Lock::of(deps.storyLock),
      .species = BirdTransportDeps::Species::of(deps.species),
  });
  routes_.own(BirdTransportName);
  if (auto added = feature->addRoutes(routes_.router()); !added) {
    report_->add(modules::Reference::OptionalFeature, BirdTransportName, added.error().message);
    routes_.router().remove(BirdTransportName);
    return;
  }
  birdTransport_ = modules::OptionalPort<features::bird_transport::BirdTransportPort>{*feature};
  birdFeature_ = std::move(feature);
}

} // namespace dwe::app
