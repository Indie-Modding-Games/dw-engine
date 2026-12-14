#pragma once

#include <GameSession.hpp>

#include <string>

namespace dwe::app {

// The name the speaker 0xFD shows (script_value.c: getSpeakerName): the player's own, or nothing
// when the session has none, so a choice row never names the species-0 placeholder.
[[nodiscard]] std::string playerDisplayName(const session::GameSession* session);

} // namespace dwe::app
