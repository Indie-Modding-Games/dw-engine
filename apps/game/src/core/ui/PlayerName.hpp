#pragma once

#include <dwe/screens/name_keys.hpp>
#include <dwe/session/game_session.hpp>

#include <string>

namespace dwe::app {

// The name the speaker 0xFD shows (script_value.c: getSpeakerName): the player's own, or the name
// species' default (NameKeys::playerDefault) when the session has none.
[[nodiscard]] std::string playerDisplayName(const session::GameSession* session,
                                            const screens::NameKeys& names);

} // namespace dwe::app
