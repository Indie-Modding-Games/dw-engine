#include "field/light/CharacterShadows.hpp"

#include <dwe/assets/map_document.hpp>
#include <dwe/game/field/npcs.hpp>
#include <dwe/render/ground_shadows.hpp>
#include <dwe/render/map_renderer.hpp>
#include <dwe/render/scene_light.hpp>
#include <dwe/scene/world.hpp>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <vector>

#include "core/display/GraphicsOptions.hpp"
#include "field/actors/ActorPoses.hpp"
#include "field/actors/FieldActor.hpp"
#include "field/actors/FieldCast.hpp"
#include "field/light/FieldGraphics.hpp"
#include "field/light/TimeOfDayLight.hpp"
#include "field/scene/FieldCore.hpp"
#include "field/sprites/ItemSprites.hpp"

namespace dwe::app {

namespace {

// drop_shadow.c: renderDropShadow: ETCDAT/SPOT256.TIM, uv 0x40, 0x80, 63 x 63 (the image the
// ground items' shadow uses, ItemSprites.cpp).
constexpr glm::vec2 ShadowTexel{64.0F, 0.0F};
constexpr glm::vec2 ShadowTexels{63.0F, 63.0F};
// map_collision.c: getTileTrigger gives -1 on a cell of raw value 0x80 or 0xFF (a byte read as
// signed), and renderDropShadow draws no shadow there.
bool castsShadowOn(const assets::MapCollision& collision, glm::vec3 feet) {
  const std::uint8_t raw = collision.value(assets::originalCellAt(feet));
  return raw != 0x80 && raw != 0xFF;
}

} // namespace

void CharacterShadows::drawShadows(float alpha) {
  std::vector<render::MapBillboard> shadows;
  const std::optional<std::size_t> texture = core_.graphics.shadows != ShadowMode::Off &&
                                                     !core_.stage.sceneryHidden &&
                                                     !core_.frame.mapLayerHidden
                                                 ? itemSprites_.groundItemTexture(std::nullopt)
                                                 : std::nullopt;
  if (!texture) {
    core_.mapRenderer->setGroundBillboards(shadows);
    return;
  }
  const render::ShadowSpot spot{.texture = *texture, .texel = ShadowTexel, .texels = ShadowTexels};
  const float hour = static_cast<float>(timeOfDayLightState_.clock->time().hour) +
                     (static_cast<float>(timeOfDayLightState_.clock->time().minute) / 60.0F);
  const render::SunShadow sun =
      core_.graphics.shadows == ShadowMode::Sun
          ? render::sunAt(hour, timeOfDayLightState_.schedule, fieldGraphicsState_.outdoor)
          : render::SunShadow{};
  // The sun's shadows first, so the round ones under the feet go over them.
  std::vector<render::ShadowCaster> casters;
  const auto cast = [&](scene::Entity entity, float radius) {
    if (!core_.world.alive(entity) || radius <= 0.0F) {
      return;
    }
    const glm::vec3 feet = actorPoses_.drawnPose(entity, alpha).position;
    if (castsShadowOn(core_.field->collision(), feet)) {
      casters.push_back({.feet = feet, .radius = radius});
    }
  };
  // model.c draws one under every character it draws: the player (PLAYER_SHADOW_ENABLED,
  // set but in the ending), the partner and the NPCs, each the size of its species.
  if (core_.stage.playerFade > 0.0F) {
    cast(core_.field->playerEntity(), core_.field->rules().player.radius);
  }
  if (!core_.stage.partnerHidden) {
    cast(core_.field->partnerEntity(), core_.field->rules().partner.mover.radius);
  }
  std::map<scene::Entity, float> npcRadii;
  for (const game::field::NpcBody& body : core_.field->npcs().bodies()) {
    npcRadii.emplace(body.entity, body.half);
  }
  for (const std::unique_ptr<FieldActor>& actor : cast_.npcActors) {
    if (std::ranges::contains(cast_.hiddenNpcs, actor->entity)) {
      continue;
    }
    const auto radius = npcRadii.find(actor->entity);
    cast(actor->entity,
         radius != npcRadii.end() ? radius->second : core_.field->rules().player.radius);
  }
  for (const render::ShadowCaster& caster : casters) {
    if (auto stretched = render::sunShadow(caster, sun, spot)) {
      shadows.push_back(*stretched);
    }
  }
  for (const render::ShadowCaster& caster : casters) {
    shadows.push_back(render::roundShadow(caster, spot));
  }
  core_.mapRenderer->setGroundBillboards(shadows);
}

} // namespace dwe::app
