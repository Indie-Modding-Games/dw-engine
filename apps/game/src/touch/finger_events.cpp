#include "finger_events.hpp"

namespace dwe::app::touch {
namespace {

std::optional<input::touch::FingerPhase> phaseOf(Uint32 type) {
  switch (type) {
  case SDL_EVENT_FINGER_DOWN:
    return input::touch::FingerPhase::Down;
  case SDL_EVENT_FINGER_MOTION:
    return input::touch::FingerPhase::Move;
  case SDL_EVENT_FINGER_UP:
    return input::touch::FingerPhase::Up;
  case SDL_EVENT_FINGER_CANCELED:
    return input::touch::FingerPhase::Cancel;
  default:
    return std::nullopt;
  }
}

} // namespace

std::optional<input::touch::FingerEvent> fingerEventOf(const SDL_Event& event) {
  const auto phase = phaseOf(event.type);
  if (!phase) {
    return std::nullopt;
  }
  return input::touch::FingerEvent{
      .phase = *phase, .id = event.tfinger.fingerID, .at = {event.tfinger.x, event.tfinger.y}};
}

} // namespace dwe::app::touch
