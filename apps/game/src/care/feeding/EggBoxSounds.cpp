#include "care/feeding/EggBoxSounds.hpp"

namespace dwe::app {

void EggBoxSounds::open(game::story::SoundPort* port) {
  if (port != nullptr && rules_.has_value()) {
    opening_ = port->playHeldSound(rules_->open.slot, rules_->open.sound);
  }
}

void EggBoxSounds::move(game::story::SoundPort* port) const {
  if (port != nullptr && rules_.has_value()) {
    port->playSound(rules_->move.slot, rules_->move.sound);
  }
}

void EggBoxSounds::choose(game::story::SoundPort* port) const {
  if (port != nullptr && rules_.has_value()) {
    port->playSound(rules_->choose.slot, rules_->choose.sound);
  }
}

void EggBoxSounds::stop(game::story::SoundPort* port) {
  if (port != nullptr && opening_.has_value()) {
    port->stopHeldSound(*opening_);
  }
  opening_.reset();
}

} // namespace dwe::app
