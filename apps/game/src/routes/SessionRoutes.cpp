#include "routes/SessionRoutes.hpp"

namespace dwe::app {

void SessionRoutes::removeOwned() {
  for (const std::string_view owner : owners_) {
    router_->remove(owner);
  }
  owners_.clear();
  for (const std::string_view owner : optionOwners_) {
    options_->remove(owner);
  }
  optionOwners_.clear();
}

void SessionRoutes::takeOutIdleOptions() {
  for (const IdleOptions& idle : idle_) {
    options_->remove(idle.owner);
  }
  idleIn_ = false;
}

void SessionRoutes::putBackIdleOptions(modules::LoadReport& report) {
  if (idleIn_) {
    return;
  }
  idleIn_ = true;
  for (const IdleOptions& idle : idle_) {
    if (auto added = idle.add(*options_); !added) {
      report.add(modules::Reference::OptionalFeature, idle.owner, added.error().message);
    }
  }
}

} // namespace dwe::app
