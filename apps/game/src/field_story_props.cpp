#include "field_story_props.hpp"

#include <AssetId.hpp>
#include <ContentId.hpp>
#include <CoreLog.hpp>
#include <CoreMath.hpp>
#include <DigimonTable.hpp>
#include <Field.hpp>
#include <FieldFeature.hpp>
#include <FieldParts.hpp>
#include <MapCamera.hpp>
#include <MapDocument.hpp>
#include <MapTable.hpp>
#include <RenderMapLayers.hpp>
#include <SceneComponents.hpp>
#include <ScenePrims.hpp>
#include <ScriptMotion.hpp>
#include <StoryScenes.hpp>

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <numbers>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "boss_arrival_scene.hpp"
#include "common.hpp"
#include "condition_point.hpp"
#include "story/props/StoryCharacters.hpp"

namespace dwe::app {

namespace {

// tickMeramonShake's POLY_FT4: the glow image at VRAM (832, 384), 8-bit, with the CLUT at (0,
// 0x1e7) (ETCDAT\SPOT256.TIM and its first palette), texels (64, 0) to (127, 63): a soft white
// disc. Its colour is MERAMON_SHAKE_RED (0, never written), _GREEN and _BLUE (0xff) over 0x80, and
// the tpage's semi-transparency is 2, the background minus the texel: cyan taken away, the screen
// red.
constexpr std::string_view ShakeImage = "texture/etcdat/spot256";
constexpr glm::vec2 ShakeImageSize{128.0F, 128.0F};
constexpr glm::vec2 ShakeTexel{64.0F, 0.0F};
constexpr float ShakeTexels = 63.0F;
constexpr glm::vec4 ShakeColor{0.0F, 255.0F / 128.0F, 255.0F / 128.0F, 1.0F};
// The original's screen, in its pixels.
constexpr glm::vec2 OriginalScreen{320.0F, 240.0F};

// spawn_sprite_at_entity: a map sprite moved to a node of a character.
void placeSprite(FieldFeature& scene, const session::SpriteAtCharacter& sprite) {
  const std::optional<scene::Entity> entity = storyCharacter(scene.field(), sprite.character);
  const render::MapCamera* camera = scene.parts().view.camera.camera();
  const auto object = static_cast<std::size_t>(sprite.object);
  const std::optional<glm::vec3> point = entity && sprite.node >= 0
                                             ? scene.parts().actors.actorPoses.entityNodePoint(
                                                   *entity, static_cast<std::uint32_t>(sprite.node))
                                             : std::nullopt;
  const auto pixel =
      point && camera != nullptr ? camera->projectToBackground(*point) : std::nullopt;
  const std::optional<glm::vec2> size = scene.parts().view.camera.mapLayers().spriteSize(object);
  if (!pixel || !size) {
    core::logDebug("[port:story] spawn_sprite_at_entity (overworld.c:992): no node {} of {} or "
                   "no sprite {} on the map; nothing moves",
                   sprite.node, sprite.character, sprite.object);
    return;
  }
  // spawnSpriteAtLocation centres the sprite on the point, in whole pixels.
  const glm::vec2 corner = glm::floor(pixel->pixel) - glm::floor(*size / 2.0F);
  scene.parts().view.camera.mapLayers().setPosition(object, corner);
  core::logDebug("[port:story] spawn_sprite_at_entity (overworld.c:992): sprite {} at background "
                 "({}, {}), node {} of {} at ({:.0f}, {:.0f}, {:.0f})",
                 sprite.object, corner.x, corner.y, sprite.node, sprite.character, point->x,
                 point->y, point->z);
}

// The shake's red square over the screen (tickMeramonShake's POLY_FT4).
void showShakeSquare(FieldFeature& scene, const ScreenShake& shake) {
  std::vector<ScenePrim> prims;
  const render::MapCamera* camera = scene.parts().view.camera.camera();
  const std::optional<rhi::TextureId> texture =
      shake.squareShown() && camera != nullptr
          ? scene.parts().overlays.sceneImages.sceneImage(ShakeImage)
          : std::nullopt;
  if (texture) {
    // The square is placed against the drawing offset, so it shakes with the picture. On a screen
    // wider (or taller) than the original's it grows by as much, so the red reaches the edges as
    // it does on 320 x 240; at 4:3 it is the original's size.
    const glm::vec2 seen = camera->visibleSize() / OriginalScreen;
    const float half = static_cast<float>(shake.squareHalf()) * std::max({1.0F, seen.x, seen.y});
    const glm::vec2 centre{static_cast<float>(shake.offset()), 0.0F};
    const glm::vec2 from = ShakeTexel / ShakeImageSize;
    const glm::vec2 to = (ShakeTexel + glm::vec2{ShakeTexels}) / ShakeImageSize;
    // At the near plane in the screen's centre: the original sorts it at ordering-table entry 9,
    // in front of the map and the characters.
    const glm::vec4 screenCentre{0.0F, 0.0F, 0.0F, 1.0F};
    ScenePrim prim{.shape = ScenePrim::Shape::Quad,
                   .color = ShakeColor,
                   .texture = *texture,
                   .blend = ScenePrimBlend::Subtractive};
    prim.corners[0] = {
        .clip = screenCentre, .offset = centre + glm::vec2{-half, -half}, .uv = from};
    prim.corners[1] = {
        .clip = screenCentre, .offset = centre + glm::vec2{half, -half}, .uv = {to.x, from.y}};
    prim.corners[2] = {
        .clip = screenCentre, .offset = centre + glm::vec2{-half, half}, .uv = {from.x, to.y}};
    prim.corners[3] = {.clip = screenCentre, .offset = centre + glm::vec2{half, half}, .uv = to};
    prims.push_back(prim);
  }
  scene.parts().overlays.storyOverlay.setStoryScreenPrims(std::move(prims));
}

} // namespace

FieldStoryProps::FieldStoryProps(FieldFeature& scene)
    : scene_{&scene}, mapProps_{scene}, bubble_{scene}, ledge_{scene} {}

void FieldStoryProps::update(session::StoryScenes& scenes) {
  const std::string& mapId = scene_->field().terrain().mapId();
  if (mapId != mapId_) {
    mapId_ = mapId;
    mapProps_.clear();
    bubble_.clear();
    ledge_.clear();
  }
  // A map change's fadeToBlack removes the fade to white (fade.c: removeObject(4005)) and fades out
  // from the shade it left.
  if (whiteFade_.active() && scene_->field().transition().mapChangePending()) {
    core::logDebug("[port:story] fadeToBlack (fade.c:73): the map change ends the fade to white "
                   "at shade {}",
                   whiteFade_.shade());
    whiteFade_.stop();
  }
  while (const auto request = scenes.requests().takePropRequest()) {
    take(*request);
  }
  mapProps_.openPile();
  // renderMapOverlays draws the mist on its screens, with the palettes the story leaves.
  std::optional<MistPalettesShown> mist;
  const assets::MapTable* maps = scene_->queries().mapTable();
  const assets::MapEntry* entry = maps != nullptr ? maps->find(mapId) : nullptr;
  const bool marked = entry != nullptr && entry->mist;
  std::optional<std::int32_t> screen = scene_->parts().overlays.fx.screenNumber();
  if (!screen && marked) {
    screen = entry->index;
  }
  if (screen) {
    if (const std::optional<session::MistLook> look = scenes.mistOn(*screen, marked)) {
      mist = MistPalettesShown{.back = look->backPalette, .front = look->frontPalette};
    }
  }
  scene_->parts().look.mistLayer.setMist(mist);
}

void FieldStoryProps::take(const session::StoryPropRequest& request) {
  if (mapProps_.take(request)) {
    return;
  }
  if (std::holds_alternative<session::ScreenShakeStarted>(request)) {
    // createMeramonShake starts over from frame 0 and the offset the drawing has now.
    core::logDebug("[port:story] createMeramonShake (map.c:5472): the screen shakes {} frames",
                   ScreenShake::Frames);
    shake_.start();
  } else if (const auto* ledge = std::get_if<session::LedgeMoves>(&request)) {
    ledge_.take(*ledge);
  } else if (const auto* sprite = std::get_if<session::SpriteAtCharacter>(&request)) {
    placeSprite(*scene_, *sprite);
  } else if (const auto* fade = std::get_if<session::WhiteFadeStarted>(&request)) {
    startWhiteFade(*fade);
  } else if (const auto* bubble = std::get_if<session::MoodBubbleShown>(&request)) {
    bubble_.take(*bubble);
  } else if (const auto* boss = std::get_if<session::BossBuildupStarted>(&request);
             boss != nullptr && boss_ != nullptr) {
    boss_->startBuildup(*boss);
  }
}

void FieldStoryProps::startWhiteFade(const session::WhiteFadeStarted& fade) {
  game::field::Field& field = scene_->field();
  if (fade.toWhite) {
    // fadeToWhite leaves FADE_PROGRESS as the last fade left it.
    whiteFade_.fadeOut(fade.frames, field.transition().fade().shadeNow().value_or(0));
  } else {
    whiteFade_.fadeIn(fade.frames);
  }
  whiteSeconds_ = 0.0;
  field.transition().fade().setShade(whiteFade_.shade());
}

void FieldStoryProps::advance(double seconds, features::field::FieldClock clock) {
  shake_.advance(seconds, clock);
  if (!features::field::sceneryMoves(clock)) {
    return;
  }
  mapProps_.advance(seconds);
  bubble_.advance(seconds);
  ledge_.advance(seconds);
  if (whiteFade_.active()) {
    whiteSeconds_ += seconds;
    while (whiteFade_.active() && whiteSeconds_ >= OriginalFrameSeconds) {
      whiteSeconds_ -= OriginalFrameSeconds;
      whiteFade_.frame();
    }
    scene_->field().transition().fade().setShade(whiteFade_.shade());
  }
}

void FieldStoryProps::show() {
  mapProps_.show();
  ledge_.show();
  scene_->parts().overlays.fx.setScreenShake(ledge_.shake() +
                                             glm::vec2{static_cast<float>(shake_.offset()), 0.0F});
  showShakeSquare(*scene_, shake_);
  bubble_.show();
}

} // namespace dwe::app
