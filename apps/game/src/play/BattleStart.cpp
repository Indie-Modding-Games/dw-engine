#include "play/BattleStart.hpp"

#include <BattleCombatant.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <MapDocument.hpp>

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "battle/screen/BattleScreen.hpp"
#include "battle_trigger.hpp"
#include "core/ui/Messages.hpp"
#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"

namespace dwe::app {

void startMapBattle(BattleScreen& screen, const assets::DigimonTable* species,
                    const FieldFeature& scene, std::string_view npcs) {
  auto started = [&]() -> core::Result<void> {
    if (species == nullptr) {
      return core::fail(std::string{messages::NoSpeciesTable});
    }
    const bool story = npcs.starts_with(StoryBattlePrefix);
    if (story) {
      npcs.remove_prefix(StoryBattlePrefix.size());
    }
    auto chosen = npcsOf(npcs);
    if (!chosen) {
      return std::unexpected{chosen.error()};
    }
    auto request = mapBattleRequest(scene.field(), scene.queries().map(), *species, *chosen);
    if (!request) {
      return std::unexpected{request.error()};
    }
    // Without NPC numbers this is the battle touching the first NPC that can fight starts: the
    // others on screen may join it, as in the story's battles with no predefined enemies.
    if (chosen->empty() && !story && !request->enemyNpcs.empty()) {
      const std::int32_t touched = request->enemyNpcs.front();
      std::vector<std::size_t> indices{static_cast<std::size_t>(touched)};
      for (const std::int32_t joiner : screen.joiningNpcs(touched, false)) {
        indices.push_back(static_cast<std::size_t>(joiner));
      }
      request = mapBattleRequest(scene.field(), scene.queries().map(), *species, indices);
      if (!request) {
        return std::unexpected{request.error()};
      }
    }
    request->request.scripted = story;
    return screen.start(std::move(request->request), std::move(request->enemyNpcs));
  }();
  if (!started) {
    core::logWarning("{}",
                     core::formatMessage(messages::BattleStartFailed, started.error().message));
  }
}

screens::AngerAnchor angerAnchorOf(const FieldFeature& fieldScene,
                                   const assets::DigimonTable* species,
                                   const game::battle::Combatant& enemy, float lift) {
  // The battle starts each enemy where its NPC stands, in world axes (mapBattleRequest): its NPC
  // is the one of its species nearest that place.
  const glm::vec2 start{static_cast<float>(enemy.position.x), static_cast<float>(enemy.position.z)};
  std::optional<glm::vec3> nearest;
  for (const assets::MapNpc& npc : fieldScene.queries().map().npcs) {
    if (npc.digimon != enemy.species) {
      continue;
    }
    const glm::vec3 at = fieldScene.field()
                             .npcs()
                             .roster()
                             .positionOf(npc.scriptId)
                             .value_or(assets::toWorldPosition(npc.position));
    if (!nearest || glm::distance(glm::vec2{at.x, at.z}, start) <
                        glm::distance(glm::vec2{nearest->x, nearest->z}, start)) {
      nearest = at;
    }
  }
  if (!nearest) {
    return std::nullopt;
  }
  glm::vec3 position = *nearest;
  const assets::DigimonRow* row = species != nullptr ? species->find(enemy.species) : nullptr;
  position.y += (row != nullptr ? static_cast<float>(row->height) : 0.0F) + lift;
  const std::optional<glm::vec2> fraction =
      fieldScene.parts().view.camera.worldToWindowFraction(position);
  if (!fraction) {
    return std::nullopt;
  }
  return screens::WindowFraction{.x = fraction->x, .y = fraction->y};
}

} // namespace dwe::app
