#include "story/props/StoryCharacters.hpp"

#include <FieldNpcs.hpp>
#include <ScriptMotion.hpp>

#include <utility>

namespace dwe::app {

std::optional<scene::Entity> storyCharacter(const game::field::Field& field,
                                            std::int64_t character) {
  if (character == game::story::PlayerScriptId) {
    return field.actors().host().entity();
  }
  if (character == game::story::PartnerScriptId) {
    return field.actors().partner().entity();
  }
  if (!std::in_range<std::int32_t>(character)) {
    return std::nullopt;
  }
  return field.npcs().roster().entityOf(static_cast<std::int32_t>(character));
}

} // namespace dwe::app
