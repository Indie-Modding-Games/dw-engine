#pragma once

#include <dwe/input/touch/controls/finger_event.hpp>

#include <SDL3/SDL_events.h>

#include <optional>

namespace dwe::app::touch {

[[nodiscard]] std::optional<input::touch::FingerEvent> fingerEventOf(const SDL_Event& event);

} // namespace dwe::app::touch
