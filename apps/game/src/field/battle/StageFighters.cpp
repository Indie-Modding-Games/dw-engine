#include "field/battle/StageFighters.hpp"

#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/content_id.hpp>
#include <dwe/assets/digimon_table.hpp>
#include <dwe/core/log.hpp>
#include <dwe/game/field/field.hpp>
#include <dwe/game/field/rules.hpp>
#include <dwe/render/model_renderer.hpp>
#include <dwe/scene/components.hpp>
#include <dwe/scene/world.hpp>

#include <format>
#include <string>
#include <utility>

#include "field/actors/FieldActor.hpp"
#include "field/actors/FieldCast.hpp"
#include "field/actors/SpeciesModels.hpp"
#include "field/scene/FieldCore.hpp"

namespace dwe::app {

namespace {

constexpr std::string_view StageFighterCharacter = "models/partner";
constexpr std::string_view SpeciesModelLeaf = "model";

} // namespace

bool StageFighters::addStageFighter(std::int32_t id, std::string_view species, glm::vec2 ground,
                                    float yaw) {
  const std::string model = std::format("{}/{}/{}", assets::SpeciesFolder,
                                        assets::contentAssetPath(species), SpeciesModelLeaf);
  auto modelId = assets::AssetId::parse(model);
  if (!modelId) {
    core::logWarning("field: the stage fighter {} ({}) is not drawn: {}", id, species,
                     modelId.error().message);
    return false;
  }
  const scene::Entity entity = core_.world.create();
  entt::registry& registry = core_.world.registry();
  scene::place(registry.emplace<scene::Transform>(entity), {ground.x, 0.0F, ground.y}, yaw);
  registry.emplace<scene::ModelRef>(entity, model);
  registry.emplace<scene::AnimationIntent>(entity, scene::AnimationIntent{});
  const game::field::NpcRules& rules = core_.field->rules().npc;
  auto actor = speciesModels_.loadActor(StageFighterCharacter, entity,
                                        {.model = model,
                                         .radius = 0.0F,
                                         .walkSpeed = rules.walkSpeed,
                                         .runSpeed = rules.runSpeed,
                                         .turnSpeed = rules.turnSpeed},
                                        *modelId, MissingClips::Drop);
  if (!actor) {
    core::logWarning("field: the stage fighter {} ({}) is not drawn: {}", id, species,
                     actor.error().message);
    core_.world.destroy(entity);
    return false;
  }
  cast_.stageFighters.emplace_back(id, std::move(*actor));
  return true;
}

void StageFighters::clearStageFighters() {
  for (const auto& [id, actor] : cast_.stageFighters) {
    core_.models->remove(actor->handle);
    core_.world.destroy(actor->entity);
  }
  cast_.stageFighters.clear();
}

} // namespace dwe::app
