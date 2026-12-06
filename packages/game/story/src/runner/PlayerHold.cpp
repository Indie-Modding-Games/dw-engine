#include "runner/PlayerHold.hpp"

#include <utility>

namespace dwe::game::story::runner {

bool PlayerHold::freeze() {
  if (frozen_) {
    return false;
  }
  frozen_ = true;
  if (control_ != nullptr) {
    control_->freeze();
  }
  return true;
}

void PlayerHold::finish() {
  if (std::exchange(frozen_, false)) {
    release();
  }
}

void PlayerHold::release() const {
  if (control_ != nullptr) {
    control_->release();
  }
}

} // namespace dwe::game::story::runner
