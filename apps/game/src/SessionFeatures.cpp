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
                                 modules::LoadReport& report)
    : ui_(&ui), router_(&router), report_(&report) {}

SessionFeatures::~SessionFeatures() = default;

void SessionFeatures::start(const SessionDeps& deps) {
  end();
  addBirdTransport(deps);
}

void SessionFeatures::end() {
  for (const std::string_view owner : owners_) {
    router_->remove(owner);
  }
  owners_.clear();
  birdTransport_ = {};
  birdFeature_.reset();
}

void SessionFeatures::addBirdTransport(const SessionDeps& deps) {
  if (deps.birdTransport == nullptr) {
    report_->disable(BirdTransportName, "the game has no bird transport");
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
  owners_.push_back(BirdTransportName);
  if (auto added = feature->addRoutes(*router_); !added) {
    report_->disable(BirdTransportName, added.error().message);
    router_->remove(BirdTransportName);
    return;
  }
  birdTransport_ = modules::OptionalPort<features::bird_transport::BirdTransportPort>{*feature};
  birdFeature_ = std::move(feature);
}

} // namespace dwe::app
