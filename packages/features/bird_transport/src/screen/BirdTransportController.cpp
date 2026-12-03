#include "screen/BirdTransportController.hpp"

#include "screen/BirdTransportPresenter.hpp"
#include "talk/BirdTransportService.hpp"

namespace dwe::features::bird_transport {

void BirdTransportController::act(routing::MenuAction action) {
  service_->act(action);
  if (!service_->active()) {
    presenter_->hide();
  }
}

bool BirdTransportController::talking() const {
  return service_->active();
}

} // namespace dwe::features::bird_transport
