#include "light/CharacterShadows.hpp"

#include <FieldActor.hpp>
#include <FieldNpcs.hpp>
#include <GraphicsOptions.hpp>
#include <MapDocument.hpp>
#include <MapRenderer.hpp>
#include <RenderGroundShadows.hpp>
#include <RenderSceneLight.hpp>
#include <SceneWorld.hpp>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <vector>

#include "actors/ActorPoses.hpp"
#include "actors/FieldCast.hpp"
#include "light/FieldGraphics.hpp"
#include "light/ShadowSpot.hpp"
#include "light/TimeOfDayLight.hpp"
#include "scene/FieldCore.hpp"
#include "sprites/ItemSprites.hpp"

namespace dwe::app {

namespace {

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
    core_.mapRenderer->billboards().setGround(shadows);
    return;
  }
  const render::ShadowSpot spot{.texture = *texture, .texel = ShadowTexel, .texels = ShadowTexels};
  const float hour = static_cast<float>(timeOfDayLightState_.clock->time().hour) +
                     (static_cast<float>(timeOfDayLightState_.clock->time().minute) / 60.0F);
  const render::SunShadow sky =
      render::sunAt(hour, timeOfDayLightState_.schedule, fieldGraphicsState_.outdoor);
  render::SunShadow sun = core_.graphics.shadows == ShadowMode::Sun ? sky : render::SunShadow{};
  sun.strength *= timeOfDayLightState_.weatherLight.sunShadow;
  // The sun's shadows first, so the round ones under the feet go over them.
  std::vector<render::ShadowCaster> casters;
  const auto cast = [&](scene::Entity entity, float radius) {
    if (!core_.world.alive(entity) || radius <= 0.0F) {
      return;
    }
    const glm::vec3 feet = actorPoses_.drawnPose(entity, alpha).position;
    if (castsShadowOn(core_.field->terrain().collision(), feet)) {
      const render::ShadowCaster caster{.feet = feet, .radius = radius};
      casters.push_back(
          core_.stage.shadowFloor ? render::casterOver(caster, *core_.stage.shadowFloor) : caster);
    }
  };
  // model.c draws one under every character it draws: the player (PLAYER_SHADOW_ENABLED,
  // set but in the ending), the partner and the NPCs, each the size of its species.
  if (core_.stage.playerFade > 0.0F) {
    cast(core_.field->actors().host().entity(), core_.field->rules().player.radius);
  }
  if (!core_.stage.partnerHidden) {
    cast(core_.field->actors().partner().entity(), core_.field->rules().partner.mover.radius);
  }
  std::map<scene::Entity, float> npcRadii;
  for (const game::field::NpcBody& body : core_.field->npcs().roster().bodies()) {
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
  if (core_.map.images.finished) {
    std::ranges::transform(shadows, shadows.begin(), [&sky](const render::MapBillboard& shadow) {
      return render::shadowOnPicture(shadow, sky.strength);
    });
  }
  core_.mapRenderer->billboards().setGround(shadows);
}

} // namespace dwe::app
