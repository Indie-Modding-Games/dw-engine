#pragma once

#include <dwe/session/game_session.hpp>

#include <string>

namespace dwe::app {

// The name the speaker 0xFD shows (script_value.c: getSpeakerName): the player's own, or the name
// table's default when the session has none.
[[nodiscard]] std::string playerDisplayName(const session::GameSession* session);

} // namespace dwe::app
