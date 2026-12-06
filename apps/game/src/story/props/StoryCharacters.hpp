#pragma once

#include <Field.hpp>
#include <SceneWorld.hpp>

#include <cstdint>
#include <optional>

namespace dwe::app {

// tamer.c: getEntityFromScriptId: 0xFD is the player, 0xFC the partner, any other id the map's NPC
// that has it.
[[nodiscard]] std::optional<scene::Entity> storyCharacter(const game::field::Field& field,
                                                          std::int64_t character);

} // namespace dwe::app
