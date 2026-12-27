#include <Field.hpp>
#include <FieldParts.hpp>
#include <MapRenderer.hpp>
#include <MapStander.hpp>
#include <ModelRenderer.hpp>
#include <ScenePrims.hpp>

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <iterator>
#include <optional>
#include <utility>
#include <vector>

#include "battle/BattleGlide.hpp"
#include "scene/FieldScene.hpp"

// FieldScene::update: one frame of the field drawn, its parts in the order the original draws them.
namespace dwe::app {

namespace {

using features::field::FieldClock;

// The click-to-move target, drawn as a small marker on the ground while the player walks to it.
constexpr render::MapMarker TargetMarker{.feet = glm::vec3{0.0F},
                                         .width = 24.0F,
                                         .height = 24.0F,
                                         .color = glm::vec4{1.0F, 0.85F, 0.3F, 1.0F}};

// A script's camera put farther than this from where it pointed cut there: its pans move less in a
// frame.
constexpr float CameraCutDistance = 500.0F;

void noteCut(FieldCore& core, const FieldCameraState& camera) {
  const FieldStage& stage = core.stage;
  const SceneShot shot{.sceneryHidden = stage.sceneryHidden,
                       .partnerHidden = stage.partnerHidden,
                       .othersHidden = stage.othersHidden,
                       .ownView = stage.view.has_value() || stage.camera.has_value()};
  const std::optional<glm::vec3> scripted = core.field->stage().camera().scripted();
  core.frame.cut = shot != core.frame.shot ||
                   (scripted && camera.cameraFocus &&
                    glm::distance(*scripted, *camera.cameraFocus) > CameraCutDistance);
  core.frame.shot = shot;
  ++core.frame.number;
}

// The held fighters and the effects are drawn gliding between the battle's frames with smooth
// motion (battle_glide.hpp); the anchors that hang on them (nodePoint, statusAnchor) follow.
void beginFrame(FieldCore& core, FieldParts& parts, float alpha) {
  core.frame.drawAhead = static_cast<double>(alpha) * core.frame.tickSeconds;
  core.frame.drawAlpha = alpha;
  noteCut(core, parts.view.cameraState);
  const double ahead = *core.frame.drawAhead;
  // The status visuals and the hit sparks: between the last frame's and this one's likewise.
  BattleVisualsState& visuals = parts.battle.battleVisualsState;
  visuals.visualsProgress =
      core.field->actors().timing().smoothMotion() && visuals.statusVisualsFrom
          ? static_cast<float>(
                std::clamp((visuals.visualsSeconds + ahead) / BattleFrameSeconds, 0.0, 1.0))
          : 1.0F;
  TechniqueEffectsState& effects = parts.techniques.techniqueEffectsState;
  if (core.field->actors().timing().smoothMotion() && !effects.effectsTo.empty()) {
    effects.effects =
        blendEffects(effects.effectsFrom, effects.effectsTo,
                     static_cast<float>(std::clamp(
                         (effects.effectsSeconds + ahead) / BattleFrameSeconds, 0.0, 1.0)));
  } else {
    effects.effects = effects.effectsTo;
  }
}

// The player's, the partner's and the co-op bodies' clips moved on: behind the game menu the
// player and the partner rest on their idle clips; a scene's clip runs while the field waits.
void animateCast(FieldCast& cast, FieldActors& actors, double frameSeconds, double animationSeconds,
                 bool menuRest) {
  ActorAnimation& animation = actors.actorAnimation;
  ClipSounds& sounds = actors.clipSounds;
  const bool playerScene = actors.playerSceneClip.holdsSceneClip();
  if (menuRest && !playerScene) {
    animation.restOnIdle(*cast.playerActor, frameSeconds);
  } else {
    animation.animate(*cast.playerActor, playerScene ? frameSeconds : animationSeconds);
  }
  sounds.playClipSounds(*cast.playerActor);
  actors.partnerSceneClip.releasePartnerClipOnce();
  if (menuRest && !actors.partnerSceneClipState.partnerClip) {
    animation.restOnIdle(*cast.partnerActor, frameSeconds);
  } else if (actors.partnerSceneClipState.partnerClip) {
    // A scene's clip runs while the field waits for the scene (the care scenes: eating, sleeping,
    // praise and scold, the toilet), with its sounds as the field's.
    actors.partnerSceneClip.animatePartnerClip(frameSeconds);
  } else {
    animation.animate(*cast.partnerActor, animationSeconds);
  }
  sounds.playClipSounds(*cast.partnerActor);
  for (auto& [id, body] : cast.coopBodies) {
    if (body.shown && body.player) {
      animation.animate(*body.player, body.sceneClip ? frameSeconds : animationSeconds);
      // A guest's field body plays its steps where the host hears them.
      if (body.fieldBody) {
        sounds.playClipSounds(*body.player);
      }
    }
    if (body.partner.shown && body.partner.actor) {
      animation.animate(*body.partner.actor, animationSeconds);
    }
  }
}

// The map's characters, objects and props, or a scene's own, and the stage's fighters.
void submitMapCharacters(FieldCore& core, FieldCast& cast, FieldParts& parts,
                         double animationSeconds, float alpha) {
  FieldActors& actors = parts.actors;
  parts.maps.props.showFigures(alpha);
  if (core.stage.showsNpcs()) {
    actors.mapNpcActors.drawNpcs(animationSeconds, alpha);
    if (!core.frame.mapLayerHidden) {
      parts.maps.mapObjectModels.submitMapObjects();
      actors.spriteStandIns.drawSpriteCharacters(animationSeconds);
    }
    parts.maps.props.submitProps();
  } else {
    parts.maps.props.submitStageProps();
    actors.mapNpcActors.drawShownNpc(animationSeconds, alpha);
  }
  for (const auto& [id, actor] : cast.stageFighters) {
    actors.actorAnimation.animate(*actor, animationSeconds);
    actors.clipSounds.playClipSounds(*actor);
    actors.actorPoses.submit(*actor, alpha, {});
  }
}

// Every model of the frame, in the original's order: the player, the other players, the map's
// characters, the battle's models, the partner and the other players' partners.
void submitModels(FieldCore& core, FieldCast& cast, FieldParts& parts, double animationSeconds,
                  float alpha) {
  ActorPoses& poses = parts.actors.actorPoses;
  const glm::vec4 tint = parts.look.timeOfDayLight.sceneryTint();
  const FieldStage& stage = core.stage;
  if (stage.showsPlayer()) {
    poses.submit(*cast.playerActor, alpha,
                 {.scale = stage.playerScale,
                  .tint = tint * glm::vec4{glm::vec3{stage.playerFade}, 1.0F},
                  .additive = stage.playerAdditive,
                  .overMist = true});
  }
  for (const auto& [id, body] : cast.coopBodies) {
    if (body.shown && body.player && stage.showsOtherPlayers()) {
      poses.submit(*body.player, alpha, {.tint = tint, .overMist = true});
    }
  }
  submitMapCharacters(core, cast, parts, animationSeconds, alpha);
  parts.techniques.techniqueEffects.submitEffectModels();
  parts.battle.statusModels.submitStatusModels();
  parts.battle.battleVisualModels.submitBattleVisualModels();
  if (stage.showsPartner()) {
    poses.submit(*cast.partnerActor, alpha,
                 {.scale = stage.partnerScale * parts.actors.speciesModelsState.partnerSpeciesScale,
                  .lift = stage.partnerLift,
                  .hiddenBones = stage.partnerHiddenBones,
                  .overMist = true});
  }
  for (const auto& [id, body] : cast.coopBodies) {
    const CoopPartner& remote = body.partner;
    if (remote.shown && remote.actor && stage.showsOtherPlayers()) {
      poses.submit(*remote.actor, alpha,
                   {.scale = glm::vec3{remote.scale}, .tint = tint, .overMist = true});
    }
  }
}

// The mist, before the models: how strongly some show over it is how they are submitted. A finished
// map's goes to its own drawer; what is left for drawPrims is the original's.
std::vector<ScenePrim> drawMist(FieldCore& core, FieldLook& look, double frameSeconds,
                                bool sceneryStill) {
  MistDrawn mist = core.mapRenderer->hasMap()
                       ? look.mistLayer.advanceMist(frameSeconds, sceneryStill)
                       : MistDrawn{};
  core.frame.shownOverMist = mist.shownOver;
  std::vector<ScenePrim> under;
  if (core.map.images.finished) {
    std::swap(under, mist.prims);
  }
  core.mistDrawer->set(std::move(under), core.mapRenderer->camera().scale());
  return std::move(mist.prims);
}

// The scene's primitives: the stage's, the effects', the battle's, the story's and the mist.
void drawPrims(FieldCore& core, FieldParts& parts, std::vector<ScenePrim> mist) {
  std::vector<ScenePrim> prims = core.stage.prims;
  const auto& hits = parts.battle.battleVisualsState.hitParticles;
  if (!core.stage.camera &&
      (!parts.overlays.fxState.fieldEffects.empty() || (hits && !hits->empty()))) {
    std::ranges::move(parts.overlays.fx.drawEffects(), std::back_inserter(prims));
  }
  if (core.mapRenderer->hasMap()) {
    const StoryOverlayState& story = parts.overlays.storyOverlayState;
    parts.techniques.effectPrims.addEffectPrims(prims);
    parts.battle.battleVisualPrims.addBattleVisualPrims(prims);
    parts.battle.battleVisualPrims.addFlattenedShotPrims(prims);
    parts.overlays.storyOverlay.addStorySprites(prims);
    parts.overlays.storyOverlay.addPointQuads(prims);
    prims.insert(prims.end(), story.minigamePrims.begin(), story.minigamePrims.end());
    // The mist (ordering-table entry 20) in front of the map's characters and effects, behind the
    // story's screen primitives (the shake's square, entry 9).
    std::ranges::move(mist, std::back_inserter(prims));
    prims.insert(prims.end(), story.storyScreenPrims.begin(), story.storyScreenPrims.end());
  }
  core.primDrawer->set(std::move(prims), core.mapRenderer->camera().scale());
}

// tamer.c: checkMapInteraction calls unsetCameraFollowPlayer when a warp fires, and map.c:
// tickCameraFollowPlayer only follows while the tamer's state is 0: the camera stays put while
// the player walks out, and in a battle (holdCamera). The sprite animations wait while paused, not
// in a battle.
std::optional<FramedPartner> framedPartner(const FieldCore& core, const FieldCast& cast,
                                           const FieldParts& parts, float alpha) {
  if (!parts.view.cameraState.frameTallPartner || cast.partnerActor == nullptr ||
      !core.stage.showsPartner()) {
    return std::nullopt;
  }
  const scene::Pose pose =
      core.field->actors().timing().drawnPose(cast.partnerActor->entity, alpha);
  const float scale =
      core.stage.partnerScale.y * parts.actors.speciesModelsState.partnerSpeciesScale;
  return FramedPartner{.feet = pose.position,
                       .height = parts.actors.clipSounds.boxOf(*cast.partnerActor).height * scale};
}

// The player and the partner, whom the map's crowns and bushes must not hide.
render::MapStanders mapStanders(const FieldCore& core, const FieldCast& cast,
                                const FieldParts& parts, float alpha) {
  constexpr float PlayerWidth = 160.0F;
  constexpr float PlayerHeight = 340.0F;
  const auto& timing = core.field->actors().timing();
  const FieldStage& stage = core.stage;
  render::MapStanders standers;
  if (stage.showsPlayer()) {
    standers[0] = {.feet = timing.drawnPose(cast.playerActor->entity, alpha).position,
                   .width = PlayerWidth * stage.playerScale.x,
                   .height = PlayerHeight * stage.playerScale.y};
  }
  if (cast.partnerActor != nullptr && stage.showsPartner()) {
    const SpeciesBox box = parts.actors.clipSounds.boxOf(*cast.partnerActor);
    const glm::vec3 scale =
        stage.partnerScale * parts.actors.speciesModelsState.partnerSpeciesScale;
    standers[1] = {.feet = timing.drawnPose(cast.partnerActor->entity, alpha).position,
                   .width = 2.0F * box.radius * scale.x,
                   .height = box.height * scale.y};
  }
  return standers;
}

glm::vec3 aheadOfRide(const game::field::FigureRide& ride) {
  const game::field::RideMark* chosen = ride.marks().chosen();
  return chosen != nullptr && ride.riding() ? (chosen->place - ride.figure()->position) / 2.0F
                                            : glm::vec3{0.0F};
}

void pointCamera(FieldCore& core, FieldCast& cast, FieldView& view, float alpha,
                 double frameSeconds, bool sceneryStill, std::optional<FramedPartner> partner) {
  scene::Pose player = core.field->actors().timing().drawnPose(cast.playerActor->entity, alpha);
  const auto& ride = core.field->stage().ride();
  if (const auto* ridden = ride.figure()) {
    // The ground under him: the map does not bob with a hop.
    player.position.y = ridden->position.y;
  }
  const std::optional<glm::vec3> scripted = core.field->stage().camera().scripted();
  FieldCameraState& camera = view.cameraState;
  player.position += camera.rideLook.settle(aheadOfRide(ride), frameSeconds);
  const bool following =
      !scripted && !camera.cameraHeld && !core.field->transition().mapChangePending();
  if (scripted) {
    camera.cameraFocus = *scripted;
  } else if (!camera.cameraFocus || following) {
    camera.cameraFocus = player.position;
  }
  core.mapRenderer->view().setWhole(
      camera.whole.settle(core.field->stage().camera().whole(), frameSeconds));
  core.mapRenderer->view().setFocusPixel(
      camera.cameraPixel
          ? camera.cameraPixel
          : view.camera.followPixel(player.position, following, partner, frameSeconds));
  core.mapRenderer->update(sceneryStill ? 0.0 : frameSeconds, frameSeconds, *camera.cameraFocus);
}

// A time-of-day fade under way does not wait while paused: map.c: tickDaytimeTransition only
// waits for GAME_STATE, which the field's pause menu leaves alone; the lights switch when it ends.
void followLight(FieldLook& look, double frameSeconds) {
  TimeOfDayLightState& light = look.timeOfDayLightState;
  if (light.lightingDelay > 0.0) {
    light.lightingDelay -= frameSeconds;
    if (light.lightingDelay <= 0.0) {
      look.timeOfDayLight.applyLighting();
    }
  }
  look.timeOfDayLight.followWeather();
  look.timeOfDayLight.followDaylight(look.graphicsState.outdoor);
}

void setMarkers(FieldCore& core, const StoryOverlayState& story) {
  std::vector<render::MapMarker> markers = story.extraMarkers;
  if (core.field->actors().host().hasMoveTarget() && !core.field->actors().host().path().empty()) {
    render::MapMarker marker = TargetMarker;
    marker.feet = core.field->actors().host().path().back();
    markers.push_back(marker);
  }
  core.mapRenderer->billboards().setMarkers(markers);
}

} // namespace

void FieldScene::update(double frameSeconds, float alpha, FieldClock clock) {
  FieldParts& parts = *parts_;
  beginFrame(core_, parts, alpha);
  // Every frame, paused too: a language picked in the pause menu repaints the signs behind it.
  parts.maps.signs.followSigns();
  const bool paused = clock != FieldClock::Running;
  const double animationSeconds = paused ? 0.0 : frameSeconds;
  // The map's sprites, the mist and the weather move on in a battle too (sceneryMoves).
  const bool sceneryStill = !features::field::sceneryMoves(clock);
  parts.actors.actorFlames.advanceFlames(animationSeconds);
  core_.frame.fighterSeconds = std::exchange(core_.frame.fighterSecondsDue, 0.0);
  animateCast(cast_, parts.actors, frameSeconds, animationSeconds, clock == FieldClock::MenuRest);
  core_.models->pollTextures();
  core_.models->clear();
  std::vector<ScenePrim> mist = drawMist(core_, parts.look, frameSeconds, sceneryStill);
  parts.maps.booths.advance(animationSeconds);
  submitModels(core_, cast_, parts, animationSeconds, alpha);
  if (!paused) {
    parts.overlays.fx.advanceObjectSmoke(frameSeconds);
  }
  core_.mapRenderer->colors().setShade(1.0F - core_.stage.sceneryDarkness);
  drawPrims(core_, parts, std::move(mist));
  core_.mapRenderer->living().standers = mapStanders(core_, cast_, parts, alpha);
  pointCamera(core_, cast_, parts.view, alpha, frameSeconds, sceneryStill,
              framedPartner(core_, cast_, parts, alpha));
  parts.look.weather.updateWeather(frameSeconds, sceneryStill);
  followLight(parts.look, frameSeconds);
  parts.look.timeOfDayLight.followGround(
      cast_.partnerActor != nullptr && cast_.partnerActor->fighter.has_value(), frameSeconds);
  setMarkers(core_, parts.overlays.storyOverlayState);
  parts.overlays.itemSprites.drawGroundItems();
  parts.look.characterShadows.drawShadows(alpha);
  parts.look.graphics.gradeScene(frameSeconds);
  core_.frame.drawAhead.reset();
}

} // namespace dwe::app
