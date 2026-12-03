#include <BirdTransportFeature.hpp>
#include <dwe/session/story_scenes.hpp>

#include <memory>
#include <utility>

#include "screen/BirdTransportController.hpp"
#include "screen/BirdTransportPresenter.hpp"
#include "talk/BirdTransportService.hpp"

namespace dwe::features::bird_transport {

void BirdTransportPort::Null::update(session::StoryScenes& scenes) {
  if (waiting_) {
    waiting_ = false;
    scenes.screenClosed();
  }
}

std::unique_ptr<BirdTransportFeature> BirdTransportFeature::create(BirdTransportDeps deps) {
  return std::unique_ptr<BirdTransportFeature>{new BirdTransportFeature{std::move(deps)}};
}

BirdTransportFeature::BirdTransportFeature(BirdTransportDeps deps)
    : deps_(std::move(deps)),
      service_(std::make_unique<BirdTransportService>(BirdTransportServiceDeps{
          .transport = deps_.transport, .sound = deps_.sound.get(), .lock = deps_.lock.get()})),
      presenter_(std::make_unique<BirdTransportPresenter>(
          BirdTransportPresenterDeps{.service = *service_,
                                     .ui = deps_.ui,
                                     .session = deps_.session,
                                     .species = deps_.species.get()})),
      controller_(std::make_unique<BirdTransportController>(*service_, *presenter_)) {}

BirdTransportFeature::~BirdTransportFeature() = default;

core::Result<void> BirdTransportFeature::addRoutes(routing::CommandRouter& router) {
  return router.add(*controller_);
}

void BirdTransportFeature::open(const BirdTransportOpening& opening) {
  if (service_->open(opening)) {
    presenter_->show();
  }
}

void BirdTransportFeature::update(session::StoryScenes& scenes) {
  if (service_->active()) {
    presenter_->publish();
  } else if (const auto closed = service_->takeClosed()) {
    scenes.screenClosed(*closed);
  }
}

void BirdTransportFeature::press(const input::InputState& input) {
  service_->press(input);
}

bool BirdTransportFeature::active() const {
  return service_->active();
}

} // namespace dwe::features::bird_transport
