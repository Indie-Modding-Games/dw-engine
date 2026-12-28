#pragma once

#include <MapCamera.hpp>
#include <MapDocument.hpp>
#include <ModelRenderer.hpp>
#include <RenderCamera.hpp>
#include <ScenePrims.hpp>
#include <SceneWorld.hpp>

#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dwe::app {

// What a scene of the original (the evolution, the death) does to the field's picture.
struct FieldStage {
  // setMapLayerEnabled(0) and *_setOtherEntitiesVisible(0) (evl.c, dooa.c, murd.c): the map and
  // the tamer are not drawn, only the partner on black.
  bool sceneryHidden = false;
  // The partner's isOnMap = 0.
  bool partnerHidden = false;
  // An NPC drawn while the scenery is hidden: the final boss alone on black (eab.c:
  // EAB_setEntitiesVisible(0) keeps entity 2).
  std::optional<scene::Entity> shownNpc;
  // The shown NPC's model is not drawn: the scene draws it itself, as wireframe (model.c:
  // renderDigimon draws entity 2 with renderWireframed while ENTITY1_WIREFRAME_TOTAL is not 16).
  bool shownNpcWired = false;
  // The partner's posData->scale, 1 being its model's size.
  glm::vec3 partnerScale{1.0F};
  // The camera the models are drawn with instead of the map's (the scene's GS_VIEWPOINT).
  std::optional<render::Camera> camera;
  // How dark the map and every character but the partner are, from 0 to 1 (evl.c: fadeoutCLUT1,
  // fadeoutCLUT2 and EVL_fadeClutBank0/1 fade their palettes to black).
  float sceneryDarkness = 0.0F;
  // The partner's palette moved toward white (render::ModelInstance::lift).
  glm::vec3 partnerLift{0.0F};
  // The partner's bones not drawn by its model, one bit a bone (a scene draws them itself).
  std::uint64_t partnerHiddenBones = 0;
  // The player's posData->scale, 1 being its model's size.
  glm::vec3 playerScale{1.0F};
  // How much of its colours the player keeps (endi.c: ENDI_fadeClut fades its palette to black).
  float playerFade = 1.0F;
  // The player drawn as additive light (endi.c: ENDI_setModelSemiTrans).
  bool playerAdditive = false;
  // The floor the shadows of those above it lie on, while someone falls to it; under the feet when
  // there is none (drop_shadow.c: renderDropShadow).
  std::optional<float> shadowFloor;
  // The scene's own primitives, back to front, drawn over the models with their depth.
  std::vector<ScenePrim> prims;
  // A stage of the scene's own instead of the map (a tournament arena: std_setup.c:
  // STD_initializeTournament): the camera everything is drawn and projected with, the map's
  // background and depth layers left out (render::MapRenderer::setStageCamera), the effects kept.
  std::optional<render::MapCameraDesc> view;
  // The props (setProps) drawn while the scenery is hidden: the stage's own (STD_renderArena0).
  std::vector<std::string> shownProps;
  // The ground a battle is fought on instead of the map's (STD_loadArenaAssets: the arena's ATR).
  std::optional<assets::MapCollision> ground;
  // The stage's own light instead of the map's (std_setup.c: STD_initializeLighting), with no
  // time-of-day tint.
  std::optional<render::ModelLighting> lighting;

  // Who of the field's characters the stage leaves drawn. The scenes take everyone but the partner
  // off the map (evl.c: EVL_setOtherEntitiesVisible(0); dooa.c: DOOA_setOtherEntitiesVisible(0)
  // and DOOA_hideAllButPartner), maybe the partner too, and put them back after
  // (EVL_setOtherEntitiesVisible(1); DOOA_setOtherEntitiesVisible(1) and
  // DOOA_showPlayerAndPartner). The original clears isOnMap and restores a saved copy; here the
  // stage only masks the drawing, so a character hidden before a scene stays hidden after it.
  [[nodiscard]] bool showsPlayer() const { return !sceneryHidden; }
  [[nodiscard]] bool showsPartner() const { return !partnerHidden; }
  // The map's characters: all while the scenery shows, else only shownNpc.
  [[nodiscard]] bool showsNpcs() const { return !sceneryHidden; }
  // The other co-op players and their partners: this player's scene is its own, so they go with
  // the scenery, and a minigame of its own (the stones game) leaves them out too.
  bool othersHidden = false;
  [[nodiscard]] bool showsOtherPlayers() const { return !sceneryHidden && !othersHidden; }
};

} // namespace dwe::app
