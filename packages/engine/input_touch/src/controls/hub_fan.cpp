#include <dwe/input/touch/controls/hub_fan.hpp>

#include <utility>

namespace dwe::input::touch {

Placement HubFan::placement(bool careShown, TouchAction action) const {
  if (!careShown) {
    return Placement::Menu;
  }
  return action != TouchAction::Praise && !open() ? Placement::Swapped : Placement::Field;
}

bool HubFan::pressHub(bool confirms) {
  hubPress_ = confirms ? HubPress::Confirm : HubPress::ToggleFan;
  if (!confirms) {
    fan_ = open() ? Fan::Closed : Fan::Open;
  }
  return confirms;
}

bool HubFan::pressBack(bool careShown) {
  if (!open() || !careShown) {
    return false;
  }
  fan_ = Fan::Closed;
  backPress_ = BackPress::CloseFan;
  return true;
}

bool HubFan::releaseBack() {
  return std::exchange(backPress_, BackPress::Button) == BackPress::CloseFan;
}

} // namespace dwe::input::touch
