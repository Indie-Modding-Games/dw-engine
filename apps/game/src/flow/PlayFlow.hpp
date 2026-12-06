#pragma once

#include "app_flow.hpp"
#include "play/session/PlaySession.hpp"

namespace dwe::app {

// The app's states over the games it plays: the title, with no game, and the game being played.
using PlayFlow = AppFlow<PlaySession>;

} // namespace dwe::app
