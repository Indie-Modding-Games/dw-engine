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
    : ui_(&ui), router_(&router), options_(&options), report_(&report) {}

SessionFeatures::~SessionFeatures() = default;

void SessionFeatures::start(const SessionDeps& deps) {
  end();
  takeOutIdleOptions();
  addBirdTransport(deps);
}

void SessionFeatures::end() {
  for (const std::string_view owner : owners_) {
    router_->remove(owner);
  }
  owners_.clear();
  for (const std::string_view owner : optionOwners_) {
    options_->remove(owner);
  }
  optionOwners_.clear();
  birdTransport_ = {};
  birdFeature_.reset();
  putBackIdleOptions();
}

void SessionFeatures::takeOutIdleOptions() {
  for (const IdleOptions& idle : idle_) {
    options_->remove(idle.owner);
  }
  idleIn_ = false;
}

void SessionFeatures::putBackIdleOptions() {
  if (idleIn_) {
    return;
  }
  idleIn_ = true;
  for (const IdleOptions& idle : idle_) {
    if (auto added = idle.add(*options_); !added) {
      report_->add(modules::Reference::OptionalFeature, idle.owner, added.error().message);
    }
  }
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
  owners_.push_back(BirdTransportName);
  if (auto added = feature->addRoutes(*router_); !added) {
    report_->add(modules::Reference::OptionalFeature, BirdTransportName, added.error().message);
    router_->remove(BirdTransportName);
    return;
  }
  birdTransport_ = modules::OptionalPort<features::bird_transport::BirdTransportPort>{*feature};
  birdFeature_ = std::move(feature);
}

} // namespace dwe::app
