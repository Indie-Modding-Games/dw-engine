#pragma once

#include <dwe/animation/animation_player.hpp>
#include <dwe/animation/chibi.hpp>
#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/character_model.hpp>
#include <dwe/assets/image.hpp>
#include <dwe/assets/map_patch.hpp>
#include <dwe/assets/map_table.hpp>
#include <dwe/assets/model_data.hpp>
#include <dwe/assets/partner_clips.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/error.hpp>
#include <dwe/core/math.hpp>
#include <dwe/game/battle/hit_particles.hpp>
#include <dwe/game/battle/status_visuals.hpp>
#include <dwe/game/field/field.hpp>
#include <dwe/game/field/rules.hpp>
#include <dwe/game/partner/field_animation.hpp>
#include <dwe/game/partner/state.hpp>
#include <dwe/game/story/story_ports.hpp>
#include <dwe/game/weather/climate.hpp>
#include <dwe/game/weather/look.hpp>
#include <dwe/render/camera.hpp>
#include <dwe/render/drawer.hpp>
#include <dwe/render/map_renderer.hpp>
#include <dwe/render/map_scene.hpp>
#include <dwe/render/model_renderer.hpp>
#include <dwe/render/renderer.hpp>
#include <dwe/render/scene_grade.hpp>
#include <dwe/render/scene_light.hpp>
#include <dwe/ruleset/game_clock.hpp>
#include <dwe/ruleset/random.hpp>
#include <dwe/scene/world.hpp>
#include <dwe/signs/map_signs.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "battle_glide.hpp"
#include "chibi_style.hpp"
#include "evolution_effects.hpp"
#include "field_camera_follow.hpp"
#include "field_clock.hpp"
#include "field_effects.hpp"
#include "field_mist.hpp"
#include "fighter_figure.hpp"
#include "graphics_options.hpp"
#include "place_command.hpp"
#include "scene_effect.hpp"
#include "scene_prims.hpp"
#include "sprite_characters.hpp"
#include "weather_drawer.hpp"

namespace dwe::ui {
class Ui;
} // namespace dwe::ui

namespace dwe::app {

// An item lying on the field's ground (item.c: spawnItem, spawnDroppedItems): its world point and
// its icon, the cell of its number in the items' image with its palette (ItemEntry::index,
// iconPalette).
struct GroundItemSprite {
  glm::vec3 position{0.0F};
  std::int32_t icon = 0;
  std::uint8_t palette = 0;
};

// An item in the player's hand (game_menu.c: renderFeedingItem): its icon at one of the player's
// model nodes, without a shadow.
struct HeldItemSprite {
  std::uint32_t node = 0;
  std::int32_t icon = 0;
  std::uint8_t palette = 0;
};

// An item flying through the air (main.c: renderThrownItem, the item the player throws in battle):
// its icon at a world point, without a shadow.
struct FlyingItemSprite {
  glm::vec3 position{0.0F};
  std::int32_t icon = 0;
  std::uint8_t palette = 0;
};

struct FieldSceneDesc {
  // The map and exit to start at; field/warps' start when not given.
  std::optional<std::string> startMap;
  std::int32_t startExit = 0;
  // A place on startMap to start at instead of its exit, as a saved game keeps it, and the
  // partner's there (next to the player when not given or taken).
  std::optional<assets::SpawnPoint> startAt;
  std::optional<assets::SpawnPoint> startPartnerAt;
  // Without startMap: the map, by its number in the original, and the exit a new game starts at
  // (map.c: initializeMap), instead of field/warps' start.
  std::optional<std::int32_t> startOriginalMap;
  std::int32_t startOriginalExit = 0;
  // The game clock, whose hour gives the time of day; it must outlive the scene.
  ruleset::GameClock* clock = nullptr;
  // Jump the clock to this time of day instead of keeping its hour.
  std::optional<render::TimeOfDay> time;
  // What the scripts' map changes read of the game, and where the triggers they set go
  // (session/field_facts.hpp). Without facts no script warp is taken.
  // NOLINTNEXTLINE(readability-redundant-member-init): the default lets designated initializers leave it out.
  game::field::GuardFacts facts = {};
  game::field::TriggerWriter writeTrigger = nullptr;
  // Start with free exploration on (game::field::ScriptWarpSetup::explore).
  bool explore = false;
  // Where HD scenery's upscaler keeps what it made (render::UpscaleCache); nothing keeps nothing.
  std::shared_ptr<const render::UpscaleCache> upscaleCache = nullptr;
};

// How long the last map change took, in milliseconds: reading the map through the VFS, entering it
// in the field and handing it to the map renderer (its uploads happen in the next frame).
struct MapChangeTiming {
  std::string from;
  std::string to;
  double loadMilliseconds = 0.0;
  double totalMilliseconds = 0.0;
};

// The field as the player sees it (R2.1-R2.9): the map drawn by MapRenderer with its camera, the
// player and the partner drawn by ModelRenderer with their animations, and game::field moving them.
// The app feeds it intents once per logic tick and draws its drawers in this order: background,
// models (opaque), map depth layers, models (translucent). It knows nothing of input devices or of
// the UI: the app reads its state for those.
// The key of a map's name among the texts (localization::mapNameKey of the map table, or
// addedMapNameKey for a map a pack adds), empty when the map has no name. The one place the app
// looks a map's name up.
[[nodiscard]] std::string mapNameKeyOf(const assets::MapTable& table, std::string_view mapId);

// A POLY_FT4 a minigame sorts at a world point's depth: its corners `offsets` original pixels
// from where the point shows (in the quad's order: 0 1 2 and 2 1 3), textured with one palette of
// an indexed image of the packs (texels, `imageSize` the whole image's) and its colour over 0x80;
// drawn opaque, the image's 0x0000 colour left out.
struct PointQuad {
  glm::vec3 point{0.0F};
  std::string image;
  std::size_t palette = 0;
  glm::vec2 imageSize{1.0F};
  std::array<glm::vec2, 4> offsets{};
  std::array<glm::vec2, 4> texels{};
  glm::vec4 color{1.0F};
};

// A GsSPRITE of an image of the packs at a world point, as the original sorts one into the ordering
// table at the point's depth: its centre `lift` original pixels above where the point shows, `side`
// original pixels wide and high times `scale`; the texels with STP add, the others are opaque (the
// sprite's semi-transparency bit, mode 1).
struct StorySprite {
  glm::vec3 point{0.0F};
  // An indexed image of the packs and the palette it is drawn with (FieldScene::stpSceneImage).
  std::string image;
  std::size_t palette = 0;
  glm::vec2 imageSize{1.0F};
  glm::vec2 texel{0.0F};
  glm::vec2 side{0.0F};
  float scale = 1.0F;
  float lift = 0.0F;
};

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

// The time of day the field turns to on reaching `hour`, if it turns. map.c: renderMap starts the
// fade only at the hours a time of day starts. A co-op game turns at any hour: its clock may pass
// such an hour unseen (its player held, a jump to the world's time), and every player is to see
// the world's time of day.
[[nodiscard]] inline std::optional<render::TimeOfDay>
timeOfDayTurn(std::int32_t hour, render::TimeOfDay shown, const render::TimeOfDaySchedule& schedule,
              bool sharedClock) {
  const render::TimeOfDay now = render::timeOfDayAt(hour, schedule);
  if (now == shown || (!sharedClock && !render::timeOfDayChangesAt(hour, schedule))) {
    return std::nullopt;
  }
  return now;
}

// The first state of the field effects' rolls (libc rand's increment).
inline constexpr std::uint64_t FieldEffectsSeed = 0x3039;
// field_scene_effects.cpp: a paletted image of the content (its asset id without the extension)
// with a row of its CLUT (its _meta palettes) and the colours a script wrote over that row, its
// colours with STP at SemiTransparentAlpha.
core::Result<assets::Image>
effectSheetImage(const assets::VirtualFileSystem& files, const std::string& image,
                 std::int32_t palette, const game::battle::EffectPaletteRow* rewritten = nullptr);
// The row of `palettes` a script rewrote for that palette, or nothing.
const game::battle::EffectPaletteRow* rewrittenRow(const game::battle::EffectPalettes& palettes,
                                                   std::int32_t palette);

// field/lights of the game pack (render::parseMapLights); none, with a warning, when it is missing
// or cannot be read: the lights are an option, never a reason not to play.
render::MapLightTable loadMapLights(const assets::VirtualFileSystem& files);
// The character document the map's NPCs are drawn with: their species' model with the partner's
// animations, whose clip ids every species shares (as FieldScene::showPartnerSpecies draws the
// partner); those a model lacks are left out.
inline constexpr std::string_view NpcCharacter = "models/partner";
// The model id a species is drawn with (the species folder's model).
[[nodiscard]] std::string speciesModelOf(std::string_view species);
// field/sprite_characters of the game pack (parseSpriteCharacters); none, with a warning, when it
// is missing or wrong.
SpriteCharacterTable loadSpriteCharacters(const assets::VirtualFileSystem& files);

// One co-op guest's field intent for a tick on the host (its commands, by its player id).
struct GuestFieldIntent {
  game::field::PlayerId id = game::field::GuestPlayerId;
  game::field::FieldInput input;
};

class FieldScene {
public:
  // Loads the field rules, the characters (models/tamer and models/partner) and the start map from
  // the VFS, which must outlive the scene, as must the renderer.
  static core::Result<std::unique_ptr<FieldScene>> create(render::Renderer& renderer,
                                                          const assets::VirtualFileSystem& files,
                                                          const FieldSceneDesc& desc);

  FieldScene(const FieldScene&) = delete;
  FieldScene& operator=(const FieldScene&) = delete;
  FieldScene(FieldScene&&) = delete;
  FieldScene& operator=(FieldScene&&) = delete;
  ~FieldScene();

  // One logic tick of the field with this intent. The owner of the game clock advances it next, by
  // the time the field played (Field::gameTimeRan), and then calls finishTick.
  void tick(const game::field::FieldInput& input, float seconds);
  // A host-authoritative online tick: the host intent drives story/world interactions; each guest's
  // intent only moves that guest's FieldPlayer through the same Field simulation (#352).
  void tick(const game::field::FieldInput& input, std::span<const GuestFieldIntent> guests,
            float seconds);
  // Ends the tick: follows the clock's time of day, and loads the map of a warp the player stepped
  // on, keeping the partner.
  void finishTick();
  // map.c: isInDaytimeTransition (inverted): the palette fade between times of day is under way,
  // from the frame the clock enters the hour that starts it (before finishTick follows the clock,
  // as the player's clock tick starts it before the partner's tickConditions) until it ends.
  [[nodiscard]] bool daytimeFadeRunning() const;
  // A co-op game's clock is the world's (timeOfDayTurn).
  void shareClock(bool on) { sharedClock_ = on; }
  // The clock's time of day at once, its fade, lights and weather done: a co-op guest's clock that
  // took the world's time, or a battle beginning while the field still fades.
  void matchClock();
  // The player turns to the partner (Field::playerFacePartner).
  void playerFacePartner();
  // Starts a logic tick of every character on the field without moving it (Field::settle): each
  // tick begins with it, so a tick the field does not run draws them where they stand. The
  // battle's glides (battle_glide.hpp) move on by the tick's `seconds`.
  void settleActors(double seconds);

  // The fishing's hold on the player (FishingScreen): one of the original's clips in place of the
  // walk's, nothing to give the player back to the field.
  void setPlayerClip(std::optional<std::uint32_t> clip);
  // A scene's clip of the player (by the original's id, startAnimation) held as setPlayerClip
  // holds it, but running while the field waits for the scene, as the partner's scene clip does;
  // nothing gives the player back to its motion.
  void playPlayerSceneClip(std::optional<std::uint32_t> clip);
  // Whether the clip setPlayerClip gave still plays.
  [[nodiscard]] bool playerClipPlaying() const;
  // The clip a scene holds the player in (setPlayerClip, playPlayerSceneClip) and the partner's
  // scene clip (playPartnerClip), with how often one started: what the other players of a co-op
  // game draw on them (apps/docs/architecture/multiplayer.md).
  [[nodiscard]] std::optional<game::field::PlayedClip> playerHeldClip() const;
  [[nodiscard]] std::optional<game::field::PlayedClip> partnerSceneClip() const;
  // Whether that clip has reached the end of its first pass, one that repeats too (animFrame ==
  // frameCount); true without a clip.
  [[nodiscard]] bool playerClipPlayedThrough() const;
  // A point in the space of one of the player's model nodes (the original's object index), in
  // original axes and units, in the world; nothing if the node is no joint of the skin.
  [[nodiscard]] std::optional<glm::vec3> playerNodePoint(std::uint32_t node,
                                                         glm::vec3 offset) const;
  // Another co-op player's body as the three above (BattleScreen::startThrow: that player's throw
  // in a battle on this game): a scene clip held over its motion, until none gives it back;
  // false when this scene draws no body for `id`.
  bool playCoopPlayerClip(game::field::PlayerId id, std::optional<std::uint32_t> clip);
  [[nodiscard]] bool coopPlayerClipPlayedThrough(game::field::PlayerId id) const;
  [[nodiscard]] std::optional<glm::vec3>
  coopPlayerNodePoint(game::field::PlayerId id, std::uint32_t node, glm::vec3 offset) const;
  // The transform of one of the player's model nodes in the world (fish.c: FISH_getBoneTransform),
  // in the world's axes; nothing if the node is no joint of the skin.
  [[nodiscard]] std::optional<glm::mat4> playerNodeTransform(std::uint32_t node) const;
  // The same point for any character drawn on the field: the player, the partner or an NPC, by
  // its entity (no offset: the node's origin); nothing for an entity not drawn or a node that is no
  // joint of its skin.
  [[nodiscard]] std::optional<glm::vec3> entityNodePoint(scene::Entity entity, std::uint32_t node,
                                                         glm::vec3 offset = glm::vec3{0.0F}) const;
  // Turns the player in place.
  void setPlayerYaw(float yaw);
  // Turns any character in place at once, drawn so this frame (a screen that runs instead of the
  // field, which interpolates no turn).
  void setEntityYaw(scene::Entity entity, float yaw);
  // Moves everything the map draws by `offset` background pixels (render::MapCamera::setShake).
  void setScreenShake(glm::vec2 offset) { mapRenderer_->setShake(offset); }
  // Whether the signs painted in the maps are written in the player's language (the pause menu's
  // "Translated signs"; apps/docs/modules/engine/signs.md). The map shown follows at the next tick.
  void setTranslatedSigns(bool translated) { translatedSigns_ = translated; }
  // The chibi style (chibi_style.hpp): whether the characters whose model comes from elsewhere
  // and is not chibi are drawn with the original's proportions, the drawing only (and the points
  // effects take from their bones).
  void setChibiMode(ChibiMode mode) { chibiMode_ = mode; }
  [[nodiscard]] ChibiMode chibiMode() const { return chibiMode_; }
  // HD scenery (hd_scenery_setting.hpp): the map drawn smooth at the window's resolution, or with
  // the original's pixels. Only the look changes.
  void setHdScenery(bool on) { mapRenderer_->setHdScenery(on); }
  // 3D characters (sprite_characters.hpp): the characters some maps draw as sprites drawn as their
  // species' models, or as the original's sprites. Only the look changes.
  void setModelCharacters(bool on);
  [[nodiscard]] bool modelCharacters() const { return modelCharacters_; }
  // More markers to draw with the click-to-move target's, until replaced (the fishing's bobber).
  void setExtraMarkers(std::vector<render::MapMarker> markers) {
    extraMarkers_ = std::move(markers);
  }
  // The items on the ground, drawn as their icons over their shadows (item.c: renderDroppedItem)
  // until replaced. The images load on first use; one that fails is logged and not drawn.
  void setGroundItems(std::vector<GroundItemSprite> items) { groundItems_ = std::move(items); }
  // The item the player holds out, drawn until replaced; nullopt for none.
  void setHeldItem(std::optional<HeldItemSprite> item) { heldItem_ = item; }
  // The item flying through the air, drawn until replaced; nullopt for none.
  // With smooth motion the item glides to each new place over a battle frame (PoseGlide).
  void setFlyingItem(std::optional<FlyingItemSprite> item);
  // Copies of a model of the packs drawn on the map at these world transforms until replaced for
  // that model (the partner's poop piles: partner_impl.c: renderPoop; the story's props:
  // field_story_props.hpp); no places draws none of it. A model loads the first time it has
  // places; one that fails is logged once and not drawn.
  void setProps(const assets::AssetId& model, std::vector<glm::mat4> places);
  // The same with a pose per copy: one matrix per joint of the model's skin, in model space (the
  // original's linked objects, e.g. a box and its lid: map_object.c: renderToyTownBoxes); a pose
  // whose count is not the skin's draws the rest pose.
  struct PropPlace {
    glm::mat4 world{1.0F};
    std::vector<glm::mat4> joints;
    // Multiplies the model's colours (eab.c: EAB_setModelColor sets its primitives' colour).
    glm::vec4 tint{1.0F};
    // Moves its texel coordinates (render::ModelInstance::texelOffset).
    glm::vec2 texelOffset{0.0F};
  };
  void setPosedProps(const assets::AssetId& model, std::vector<PropPlace> places);
  // Draws the booths of the current map's extra toilets while they are on, and none while off or
  // on another map (game::field::Field::extraToiletsHere); call it after each map entry and after
  // the option changes.
  void showExtraToilets();
  // Screen sprites the story hangs at world points until replaced (the mood bubble:
  // field_story_props.hpp).
  void setStorySprites(std::vector<StorySprite> sprites) { storySprites_ = std::move(sprites); }
  // The NPCs the story took off the map without unloading them (isOnMap = 0: eab.c:
  // EAB_startBuildup), not drawn until replaced; their owner sets them every frame.
  void setHiddenNpcs(std::vector<scene::Entity> npcs) { hiddenNpcs_ = std::move(npcs); }
  // The slot a map NPC's clips play their own sounds (bank 4) from: stats.current.vabId, which a
  // battle or a scene sets (eab.c: EAB_tickSpawn). Nothing happens for another entity.
  void setNpcSoundSlot(scene::Entity npc, std::int64_t slot);
  // Primitives the story draws over the whole field picture, in front of everything the map draws
  // and behind the interface, until replaced (the shake's red square: field_story_props.hpp).
  void setStoryScreenPrims(std::vector<ScenePrim> prims) { storyScreenPrims_ = std::move(prims); }
  // The mist's palettes this frame (field_mist.hpp), from the story (session::StoryScenes::mistOn);
  // nothing draws no mist.
  void setMist(std::optional<MistPalettesShown> mist) { mistShown_ = mist; }
  // The weather (game::weather, an engine improvement; field_scene_weather.cpp): the playthrough's
  // seed (session::WeatherSeed), whether the option shows it (shown or hidden at once), and a kind
  // forced on every map that has weather (--weather, for captures).
  void setWeatherSeed(std::uint64_t seed);
  void setWeatherEnabled(bool enabled);
  void forceWeather(std::optional<game::weather::WeatherKind> kind);
  [[nodiscard]] bool weatherEnabled() const { return weatherEnabled_; }
  // Co-op (#455): this world's roll, the one a host tells its guests, and a guest's field rolling
  // the host's in place of its own (nothing goes back to its own).
  [[nodiscard]] game::weather::WeatherRoll weatherRoll() const {
    return {.seed = weatherSeed_, .seasonal = seasonsEnabled_};
  }
  void followWeather(std::optional<game::weather::WeatherRoll> host);
  // The weather shown this frame, read-only, faded between kinds: its kind, cloud cover, rain,
  // snow and sunshine, each 0 to 1 (WeatherLook). For the lighting pass (dim the light and the
  // shadows under clouds) and the ambience; None on maps without weather or with the option off.
  // Its fog is left out where the map draws its own mist (weatherShown_).
  [[nodiscard]] const game::weather::WeatherLook& weather() const { return weatherShown_; }
  // The climate area of the map shown (field/weather.yaml), nothing for a map without weather.
  [[nodiscard]] const game::weather::ClimateArea* weatherArea() const { return weatherArea_; }
  // Seconds of weather animation (they stop with the pause): the clock of the particles and of the
  // storm's lightning, which its thunder follows.
  [[nodiscard]] double weatherSeconds() const { return weatherSeconds_; }
  // The seasons (game::weather, an engine improvement; field_scene_weather.cpp): whether the
  // option shows them (shown or hidden at once; off draws and rolls the weather exactly as without
  // seasons), and a season forced in place of the calendar's (--season, for captures: the look and
  // the name; the weather keeps the calendar's odds).
  void setSeasonsEnabled(bool enabled);
  void forceSeason(std::optional<game::weather::Season> season);
  [[nodiscard]] bool seasonsEnabled() const { return seasonsEnabled_; }
  // The calendar's season (or the forced one), on every map; nothing with the option off or a pack
  // without seasons.
  [[nodiscard]] std::optional<game::weather::Season> season() const;
  // The season shown this frame on the map, faded: its grade and its falling petals or leaves;
  // neutral on maps without weather and with the option off.
  [[nodiscard]] const game::weather::SeasonLook& seasonLook() const { return seasonBlend_.look(); }
  // The original's number of the map shown (MapEntry::index), nothing for a map a pack added.
  [[nodiscard]] std::optional<std::int32_t> screenNumber() const;
  // A minigame's quads at world points, until replaced (the curling's aim line).
  void setPointQuads(std::vector<PointQuad> quads) { pointQuads_ = std::move(quads); }
  // A minigame's primitives in the scene, until replaced (the fishing's line and sea serpent).
  void setMinigamePrims(std::vector<ScenePrim> prims) { minigamePrims_ = std::move(prims); }
  // The background pixel the map's camera centres on instead of following the player, until
  // cleared (the fishing's camera; nothing gives the camera back to the field).
  void setCameraPixel(std::optional<glm::vec2> pixel) { cameraPixel_ = pixel; }
  // While held the camera stays where it points: map.c: tickCameraFollowPlayer follows the player
  // only in its state 0, never in a battle, where the player runs back on screen.
  void holdCamera(bool held) { cameraHeld_ = held; }
  // The map's camera, while a map is shown.
  [[nodiscard]] const render::MapCamera* camera() const;

  // Prepares the next frame: advances the animations by frameSeconds (not while paused, but the
  // player's and the partner's idle clips behind the game menu: FieldClock; a time-of-day fade
  // under way goes on), places the characters between the last two ticks (alpha from
  // core::FixedStep) and points the camera at the player, except while the player walks out of the
  // map.
  void update(double frameSeconds, float alpha, FieldClock clock);
  // The partner's conditions and happiness, which pick the clips it stands, walks and gestures
  // with (partner.c: setPartnerIdle, setPartnerSlowWalking, updateConditionAnimation).
  void setPartnerMood(const game::partner::Conditions& conditions, std::int32_t happiness);

  // The partner's bones and faces posed as it is drawn now, for a scene's effects.
  [[nodiscard]] const EvolutionBody& partnerBody() const { return partnerBody_; }
  // Where the partner's condition effects hang now, in the world (effect_common.c:
  // translateConditionFXToEntity); nothing for a species without that point or with no partner.
  [[nodiscard]] std::optional<glm::vec3> partnerConditionPoint() const;
  // How the models' lights brighten a face turned to `normal` (world space), 1 leaving its texels
  // as they are, up to 2 (the models' shading: ambient plus the three lights).
  [[nodiscard]] glm::vec3 modelLight(glm::vec3 normal) const;
  // A map NPC's faces posed as it is drawn now, every bone's, textured with its model's images;
  // none when the entity is not one of the map's NPCs.
  [[nodiscard]] std::vector<BodyFace> npcFaces(scene::Entity entity);
  // An image of the base pack ("texture/etcdat/spot256", "...?palette=1") as a texture for scene
  // primitives, every drawn texel opaque (alpha 255); loaded once. Nothing when it cannot load.
  [[nodiscard]] std::optional<rhi::TextureId> sceneImage(std::string_view source);
  // The faces of each object of a model of the base pack ("model/etcdat/tama", the death's egg),
  // in the model's own space, textured; loaded once. Nothing when it cannot load.
  [[nodiscard]] const std::vector<std::vector<BodyFace>>* sceneModelFaces(std::string_view asset);
  // The renderer's 1 x 1 white texture.
  [[nodiscard]] rhi::TextureId whiteTexture() const { return renderer_->whiteTexture(); }
  // One palette of an indexed image of the base pack ("texture/etcdat/etctim/002") as a texture
  // for scene primitives that keeps the original's STP bit of each colour (alpha 128, else 255;
  // 0x0000 transparent), for ScenePrim::stpMask; loaded once. Nothing when it cannot load.
  [[nodiscard]] std::optional<rhi::TextureId> stpSceneImage(std::string_view asset,
                                                            std::size_t palette);

  // The field's own clouds, sparks, healing particles and butterfly (field_effects.hpp): they
  // tick with the field's logic ticks, a frame of the original at a time, and go with the map.
  [[nodiscard]] FieldEffects& fieldEffects() { return fieldEffects_; }
  // overworld.c: createNinjamonEffect (story routine 38): the map's first 41 sprite objects drift
  // away as smoke for 60 frames, then hide.
  void startObjectSmoke();
  // Where the partner's condition effects hang (effect_common.c: translateConditionFXToEntity
  // with CONDITION_FX_OFFSETS of its species): a node of its model and an offset in the node's
  // space, in the original's axes and units; set by the owner; nothing draws no butterfly.
  void setPartnerConditionPoint(std::optional<std::pair<std::uint32_t, glm::vec3>> point) {
    partnerConditionPoint_ = point;
  }

  // The scene drawers for FrameDesc::scene, in order.
  [[nodiscard]] std::span<render::Drawer* const> drawers() {
    // A stage with a view of its own keeps the map renderer's drawers for the effects.
    return (stage_.sceneryHidden && !stage_.view) || mapLayerHidden_
               ? std::span<render::Drawer* const>{stageDrawers_}
               : std::span<render::Drawer* const>{drawers_};
  }
  // HD scenery's background pass for FrameDesc::textureScenes, while drawers() draw the map
  // (render::MapRenderer::hdSceneryScene).
  [[nodiscard]] std::optional<render::TextureScene> hdSceneryScene() const {
    if ((stage_.sceneryHidden && !stage_.view) || mapLayerHidden_) {
      return std::nullopt;
    }
    return mapRenderer_->hdSceneryScene();
  }

  // The field's enhanced graphics (field_scene_graphics.cpp; apps/docs/architecture/render.md,
  // «Paso de luz y color»): the options the next updates draw with. The sharpness options (scenery
  // quality, the models' texture filter) apply at once.
  void setGraphics(const GraphicsOptions& options);
  [[nodiscard]] const GraphicsOptions& graphics() const { return graphics_; }
  // The light and colour pass for FrameDesc::post: while the map is shown and an option wants it,
  // nothing otherwise.
  [[nodiscard]] render::Drawer* postDrawer();

  // The ground point under a window pixel (drawable pixels, as MouseMoved gives), for
  // click-to-move.
  [[nodiscard]] std::optional<glm::vec3> pickGround(glm::vec2 windowPixel) const;
  // Where a world point appears in the window, in drawable pixels; nothing if it is behind the
  // camera.
  [[nodiscard]] std::optional<glm::vec2> worldToWindow(glm::vec3 world) const;
  // The same point as fractions of the window's width and height from its top-left corner.
  [[nodiscard]] std::optional<glm::vec2> worldToWindowFraction(glm::vec3 world) const;
  // Whether a world point is out of the camera's view with the original's margin around the
  // screen (map.c: isTileOffScreen).
  [[nodiscard]] bool offScreen(glm::vec3 point) const;

  // Draws the partner as this species (its model in the base pack, digimon/<species>/model) with
  // models/partner's animations, which are the same ids for every partner; nothing changes if it is
  // drawn so already. On a failure the partner keeps its model.
  core::Result<void> showPartnerSpecies(std::string_view species);
  [[nodiscard]] std::string drawnSpeciesOf(std::string_view species) const {
    return drawnSpecies_ ? drawnSpecies_(species) : std::string{species};
  }
  // The radius of a species in the species table, 0 when unknown: it sizes the partner on the field
  // (showPartnerSpecies). Without it the field keeps the radius of field/rules.
  void attachSpeciesRadius(std::function<float(std::string_view)> radius) {
    speciesRadius_ = std::move(radius);
  }
  // The clips a species' model lacks and the clip played instead (a ruleset's species patches:
  // clips), for showPartnerSpecies. Without it a model must have every partner clip.
  using ClipStandIns = std::map<std::uint32_t, std::uint32_t>;
  void attachSpeciesClips(std::function<ClipStandIns(std::string_view)> clips) {
    speciesClips_ = std::move(clips);
  }
  // Unset, each species draws as itself; a form with no model (WereGarurumon) as its origin.
  void attachDrawnSpecies(std::function<std::string(std::string_view)> drawn) {
    drawnSpecies_ = std::move(drawn);
  }
  // The size a species' partner is drawn at in the field, 1 for the original's (a ruleset's species
  // patches: field_scale); its radius scales with it.
  void attachSpeciesScale(std::function<float(std::string_view)> scale) {
    speciesScale_ = std::move(scale);
  }
  // Changes a map's NPCs as it loads, before the field places them (a randomized run's enemies).
  using MapNpcsHook = std::function<void(std::string_view map, std::span<assets::MapNpc> npcs)>;
  void attachMapNpcs(MapNpcsHook hook) { mapNpcs_ = std::move(hook); }
  // The box of a species in the species table, which says whether its entity shows on screen.
  struct SpeciesBox {
    float radius = 0.0F;
    float height = 0.0F;
  };
  // Where the field's clips play their sounds (anim.c: tickAnimation, instruction 0x4000), such as
  // the steps of the walk and run clips, the care scenes' and the battle's: the player's always
  // (its isOnScreen stays 1), the partner's and the NPCs' while their species' box shows on screen
  // (map.c: entityIsOffScreen(entity, 320, 240)), the fighters' if they showed when the battle
  // took them. Without it the clips play silent. The sound port must outlive the scene.
  void attachSound(game::story::SoundPort* sound,
                   std::function<std::optional<SpeciesBox>(std::string_view)> box) {
    sound_ = sound;
    speciesBox_ = std::move(box);
  }
  // Enters the original's map with this index at this exit, keeping the partner (a scene's map
  // change: map.c: changeToDeathMap).
  core::Result<void> enterOriginalMap(std::int32_t index, std::int32_t exit);
  // A map editor's reload (the control channel's reload_map, apps/docs/guides/remote-control.md):
  // the field's rules, the scripts' map changes and the map table read again from the packs, then
  // the current map read again and entered: by `exit` when given, else where the player and the
  // partner stand, without a fade. The story and the session stay as they are; the session sees a
  // map entered (mapSerial) and runs what a map's entry runs. Refused while a map change is under
  // way; on an error the map stays as it was, though the rules may already be the new ones.
  core::Result<void> reloadMap(std::optional<std::int32_t> exit);
  // A map editor's preview (the control channel's preview_map): a patch put over the packs' data
  // and patches of the map shown, last, in memory only. The preview belongs to its map: entering
  // any other map, or reloadMap, drops it. A patch that changes nothing but the collision, over no
  // preview or a preview of the collision alone, swaps the field's collision grid in place (the
  // cells a script closed open again); any other enters the map again where the player and the
  // partner stand, without reading the packs' list, the rules or the scripts' map changes again.
  struct MapPreview {
    std::string map;
    assets::MapPatchText patch;
    bool onlyCollision = false;
  };
  // Refused when `mapId` is not the map shown, while a map change is under way, or for a patch
  // that is wrong or does not apply (the error names the patch's file and line). True when the
  // map was entered again, false when the collision was swapped in place. On an error the last
  // preview stays.
  core::Result<bool> previewMap(const std::string& mapId, assets::MapPatchText patch);
  // Drops the preview, giving the map shown back as the packs give it (in place, or entered again
  // where everyone stands). False when there was no preview.
  core::Result<bool> clearPreview();
  [[nodiscard]] const std::optional<MapPreview>& preview() const { return preview_; }
  // What a scene does to the picture; a default FieldStage gives the field its own back.
  void setStage(const FieldStage& stage);
  [[nodiscard]] const FieldStage& stage() const { return stage_; }
  // Plays this clip of the partner (by the original's id, startAnimation) instead of the one its
  // motion picks, until nothing gives the partner back to its motion. A clip the model lacks is
  // logged and the partner keeps its motion. With `moves` the clip's root motion carries the
  // partner over the ground, turned to where it faces (anim.c: applyRootMomentum), as the sleep's
  // lie-down does; without it the partner stays where it stands.
  void playPartnerClip(std::optional<std::uint32_t> clipId, bool moves = false);
  // Whether the partner's scene clip has reached the end of its first pass (animFrame ==
  // frameCount), one that repeats too.
  [[nodiscard]] bool partnerClipFinished() const;
  // Frames of the original left in the partner's scene clip, all its rounds counted (anim.c:
  // frameCount - animFrame): infinite before it starts, 0 or less once it has ended, and 0 for a
  // clip the model lacks.
  [[nodiscard]] double partnerClipFramesLeft() const;
  // Plays the partner's clip once with no scene waiting for it, as the original's partner does
  // back in its normal state (partner_impl.c: partnerHandleFoodFeed, clip 0xb): the partner goes
  // back to its motion once the clip ends or the field moves it.
  void playPartnerClipOnce(std::uint32_t clipId);

  // The battle holds the partner (no slot) or the map's NPC in this slot (MapDocument::npcs
  // index; NPCs can share a script id, never a slot): it stands,
  // faces and plays as the figure says, the field's motion (following, wandering, looking at the
  // player) set aside until releaseFighters. False when no such NPC is drawn.
  bool holdFighter(std::optional<std::int32_t> npc, const FighterFigure& figure);
  // Where a held fighter's feet show in the window, as fractions of its size (utils.c:
  // getEntityScreenPos(entity, 0): the root of its model, which stands where it stands); nothing
  // when the field does not draw it or it is behind the camera.
  [[nodiscard]] std::optional<glm::vec2> fighterFeetOnWindow(std::optional<std::int32_t> npc) const;
  // Where one node of a held fighter's model shows in the window, as fractions of its size
  // (utils.c: getEntityScreenPos(entity, node): the origin of that object as the pose leaves it);
  // nothing when the field does not draw the fighter, the node is no joint of its skin or it is
  // behind the camera.
  // `rightward` moves the point that many world units to the screen's right first (std_main.c:
  // STD_renderPlayerMarker shifts its mark by the fighter's half radius at the node's depth).
  [[nodiscard]] std::optional<glm::vec2> fighterNodeOnWindow(std::optional<std::int32_t> npc,
                                                             std::uint32_t node,
                                                             float rightward = 0.0F) const;
  // Where one node of the player's model shows in the window, as fractions of its size (utils.c:
  // getEntityScreenPos(ENTITY_TABLE[0], node), as for a fighter's); nothing when the node is no
  // joint of its skin or it is behind the camera.
  [[nodiscard]] std::optional<glm::vec2> playerNodeOnWindow(std::uint32_t node) const;
  // Where each stun sign over a fighter stands (the foot of its post), as fractions of
  // the window; the sign itself is the original's size on screen (screens: stun_signs.hpp).
  [[nodiscard]] std::vector<glm::vec2> stunSignsOnWindow() const;
  // The battle's time for the held fighters' clips, which run while the field waits.
  void runFighters(double seconds) { fighterSecondsDue_ += seconds; }
  // Whether the held fighter's clip, the figure's, has played through once (anim.c: animFlag 1
  // off); true when the field does not show it.
  [[nodiscard]] bool fighterPlayedThrough(std::optional<std::int32_t> npc,
                                          const FighterFigure& figure);
  // The model a held fighter is drawn with; null when the field does not draw it.
  [[nodiscard]] const assets::ModelData* fighterModel(std::optional<std::int32_t> npc) const;
  // The joint of a held fighter's model a technique effect's joint is (Actor::effectJoints): the
  // same one unless its clips were made from another skeleton.
  [[nodiscard]] std::int32_t fighterEffectJoint(std::optional<std::int32_t> npc,
                                                std::int32_t joint) const;
  // The field takes the fighters back where they stand; a fixed fight's enemies stay there for
  // the scene that follows (game::field::releasedNpcSpot).
  void releaseFighters(bool fixedFight = false);
  // Whose partner a battle's partner (fighter 0, no NPC slot) is drawn on: this game's own (none),
  // or in co-op another player's (apps/docs/architecture/multiplayer.md, §6 decision 3: the partner
  // of who started the battle fights), the one the scene draws for that player id.
  void setBattlePartner(std::optional<game::field::PlayerId> owner) { battlePartner_ = owner; }
  [[nodiscard]] std::optional<game::field::PlayerId> battlePartner() const {
    return battlePartner_;
  }
  // A co-op battle's other partners (apps/docs/architecture/coop-combat.md §4) are held by this
  // slot (below the NPCs' and the stage fighters'): player `owner`'s partner, this game's own when
  // the scene draws no other player by that id.
  [[nodiscard]] static constexpr std::int32_t allyFighterSlot(game::field::PlayerId owner) {
    return -2 - static_cast<std::int32_t>(owner);
  }
  // The bodies a battle holds now (the partner, no slot, the map's NPCs and the co-op allies by
  // slot), as the battle left them: what the co-op host shows the guest of its battle.
  struct HeldFigure {
    std::optional<std::int32_t> npc;
    FighterFigure figure;
  };
  [[nodiscard]] std::vector<HeldFigure> heldFigures() const;
  // A fighter of a stage of the scene's own that is no NPC of the map (a tournament's rival:
  // std_setup.c: STD_initializeOpponent's entity, placed by std_main.c: STD_placePlayer2): drawn
  // as this species with the NPCs' animations, scenery hidden or not, and held by the battle under
  // `id` as an NPC is under its slot, until clearStageFighters. False, logged, when its model
  // does not load.
  bool addStageFighter(std::int32_t id, std::string_view species, glm::vec2 ground, float yaw);
  void clearStageFighters();
  // A held fighter's pose now, one local transform per node of fighterModel(npc); nothing when the
  // field does not draw it.
  [[nodiscard]] std::optional<std::span<const assets::NodeTransform>>
  fighterPose(std::optional<std::int32_t> npc) const;
  // What the techniques' effects drew on the battle's last frame, drawn until replaced: sprites
  // with the move's effect texture, objects of its effect model. Each texture and model loads on
  // first use; one that fails is logged and not drawn.
  // `frame` counts the battle's frames: a new one starts the effects' glide from the last frame's
  // (battle_glide.hpp: blendEffects) while smooth motion is on.
  void setEffects(std::vector<SceneEffect> effects, std::uint64_t frame);
  // A technique hid the map's layer this frame (battle_effect.c: BTL_disableMapLayer,
  // setMapLayerEnabled(0)): the map's picture and its objects are not drawn, the fighters are.
  void setMapLayerHidden(bool hidden) { mapLayerHidden_ = hidden; }
  // A fighter as its status visuals see it: its actor (none for the partner) and its species'
  // height and radius (the species table).
  struct StatusBody {
    std::optional<std::int32_t> npc;
    std::int32_t height = 0;
    std::int32_t radius = 0;
    // CONDITION_FX_OFFSETS of its species: the model node and the offset from it (original axes)
    // the poison and the confusion hang from; nothing for a species without one.
    std::optional<std::pair<std::uint32_t, glm::vec3>> conditionFx;
  };
  // What the fighters' statuses show over them (game::battle::StatusVisuals), with the fighters by
  // their battle ids; nothing outside a battle (field_scene_status.cpp).
  // A new frame of them (StatusVisuals::frames one on) keeps the last one's, and the hit
  // particles', for smooth motion to draw between the two (battle_glide.hpp).
  void setStatusVisuals(std::optional<game::battle::StatusVisuals> visuals,
                        std::vector<StatusBody> bodies);
  // The battle's hit sparks, the particles they leave on the fighters and their clouds
  // (game::battle::HitParticles), drawn with the field's effects on the fighters of the last
  // setStatusVisuals; nothing outside a battle (field_scene_fx.cpp).
  void setHitParticles(std::optional<game::battle::HitParticles> particles) {
    hitParticles_ = std::move(particles);
  }
  // A flattened fighter's shot in flight (game::battle::FlattenedShot) and its sprite: where it is
  // on the battle's ground (the world's x and z), its height over the ground, the way it flies (a
  // unit vector on the ground) and the first texel column of its sprite in DEFEFF's strip
  // (data/battle's flattened_shots, before BTL_renderAuraProjectile's 0x60).
  struct ShotSprite {
    std::size_t attacker = 0;
    glm::vec2 at{0.0F};
    float height = 0.0F;
    glm::vec2 facing{0.0F, 1.0F};
    std::int32_t column = 0;
  };
  // The shots drawn this frame; none outside a battle.
  void setFlattenedShots(std::vector<ShotSprite> shots) { flattenedShots_ = std::move(shots); }
  // The map's camera, which a scene's camera starts from.
  [[nodiscard]] const render::MapCamera& mapCamera() const { return mapRenderer_->camera(); }
  // The model the partner is drawn with.
  [[nodiscard]] const assets::AssetId& partnerModel() const {
    return partnerActor_->character.model;
  }

  [[nodiscard]] const game::field::Field& field() const { return *field_; }
  // The field's NPCs, for the story's NPC orders.
  [[nodiscard]] game::field::FieldNpcs& npcs() { return field_->npcs(); }
  // The scene's entities, for the story's stage to read where an NPC stands.
  [[nodiscard]] const scene::World& world() const { return world_; }
  // The story's side of the field (story_field_link.hpp): a script's map change, and whether the
  // story runs the map's cells (Field::startScriptedMapChange, Field::setStoryCells).
  void startScriptedMapChange(game::field::MapChange change, bool showName) {
    field_->startScriptedMapChange(std::move(change), showName);
  }
  void setStoryCells(bool storyCells) { field_->setStoryCells(storyCells); }
  // The map table the scene names its maps with, if the packs have one.
  [[nodiscard]] const assets::MapTable* mapTable() const {
    return mapTable_ ? &*mapTable_ : nullptr;
  }
  // The field the story's scripted moves drive (game::field::Field::holdForScript).
  [[nodiscard]] game::field::Field& field() { return *field_; }
  // Adds and renders guest `id` of a co-op game as a field body of its own, with its partner of
  // `partnerSpecies` following it (none when empty). The host uses this for each guest that
  // completed the handshake. Calling it again adds only what is missing.
  core::Result<void> addCoopGuest(game::field::PlayerId id, std::string_view partnerSpecies = {});
  // Takes another player of a co-op game and its partner out of this scene, its field body too
  // (the player left the session): nothing of it stays drawn.
  void removeCoopPlayer(game::field::PlayerId id);
  // Hides or shows guest `id`'s field body and its partner (CoopHostWorld::away); a partner the
  // battle holds stays the battle's.
  void showCoopGuest(game::field::PlayerId id, bool shown);
  // Presents another player `id` of a co-op game and its partner (of `partnerSpecies`) as the host
  // reported them, already smoothed for this frame. Render-only: no collision, triggers or world
  // simulation of this instance takes them in; a missing state hides that body.
  // `playerClip` and `partnerClip` are what their owner's scripts play on them (a gym course).
  core::Result<void> presentCoopPlayer(game::field::PlayerId id,
                                       std::optional<game::field::CharacterState> player,
                                       std::optional<game::field::CharacterState> partner = {},
                                       std::string_view partnerSpecies = {},
                                       std::optional<game::field::PlayedClip> playerClip = {},
                                       std::optional<game::field::PlayedClip> partnerClip = {});
  // Empty while that player has no partner.
  [[nodiscard]] std::string_view coopPartnerSpecies(game::field::PlayerId id) const;
  // A co-op guest's own player, put where the host says (a PlayerCorrection, #354): on this map at
  // once; on another through a map change that arrives at `at` (the exit, if any, is the one the
  // host came in by, for the change's look; the place is `at` either way). `reload` loads this map
  // again too (a script's warp reset the room on the host); `beside` stands next to whoever is at
  // `at` instead (Field::spotBeside, «Go to»).
  void moveCoopSelf(const std::string& mapId, std::optional<std::int32_t> exit,
                    assets::SpawnPoint at, bool reload = false, bool beside = false);
  // Whether the field still goes to the map moveCoopSelf asked for.
  [[nodiscard]] bool movingCoopSelf() const { return coopArrival_.has_value(); }
  // The other players this scene draws, by id (field bodies on the host, presented ones on a
  // guest).
  [[nodiscard]] std::vector<game::field::PlayerId> coopPlayers() const;
  // Where co-op player `id` is drawn now; nothing while it is hidden.
  [[nodiscard]] std::optional<game::field::CharacterState>
  coopDrawnPose(game::field::PlayerId id) const;
  // Where co-op player `id`'s partner is drawn now; nothing while it is hidden.
  [[nodiscard]] std::optional<glm::vec3> coopDrawnPartnerAt(game::field::PlayerId id) const;
  // Where co-op player `id` and its partner stand for a battle: its bodies in this field (a host's
  // guest), or as drawn when another game runs it (a map lead's battles, #450).
  struct CoopStanding {
    glm::vec3 player{};
    glm::vec3 partner{};
  };
  [[nodiscard]] std::optional<CoopStanding> coopStandingOf(game::field::PlayerId id) const;
  // Where co-op player `id`'s head lands in the window (fractions of it, outside 0..1 off it).
  // Nothing while it is not drawn in this field or the map's camera cannot project it.
  [[nodiscard]] std::optional<glm::vec2> coopHeadInWindow(game::field::PlayerId id) const;
  // The map's sprite objects, which scripts and the gym's courses move (overworld.c:
  // tickMoveObjectTo, moveMapObjectsWithLimit).
  [[nodiscard]] render::MapDepthLayers& mapLayers() { return mapRenderer_->layers(); }
  // How fast the clip with the original's animation id carries the player or the partner over the
  // ground, world units a second: its root's speed (anim.c: applyRootMomentum); 0 without it.
  [[nodiscard]] float clipGroundSpeed(scene::Entity entity, std::uint32_t clip) const;
  // How fast the field walks or runs the player, the partner or a map NPC, world units a second.
  [[nodiscard]] float moverSpeed(scene::Entity entity, bool running) const;
  // Whether the clip a script last started on the player, the partner or a map NPC has played
  // through once (anim.c: animFrame reaching frameCount); true without such an actor.
  [[nodiscard]] bool clipPlayedThrough(scene::Entity entity) const;
  // Free exploration (game::field::Field::setExplore) and the answer to its choice
  // (Field::chooseDestination).
  void setExplore(bool explore) { field_->setExplore(explore); }
  void chooseDestination(std::optional<std::size_t> place) { field_->chooseDestination(place); }
  // Decides the map's script warp cells again after what their guards read changed
  // (Field::refreshScriptWarps).
  void refreshScriptWarps() { field_->refreshScriptWarps(); }
  // Puts a character at a ground point and facing at once, at the height it stands
  // (Field::placeAt); false when the map has no NPC with that script id.
  bool place(const Placement& placement);
  // The story's edits of the map shown, until a map is entered again (story_map_edits.cpp): an
  // object's flag (overworld.c: setMapObjectsFlag) and a rectangle of cells that stop movement
  // (map_collision.c: setImpassableRect).
  void setMapObjectFlag(std::int32_t object, std::int32_t flag);
  void blockCells(assets::CollisionCell from, std::int32_t width, std::int32_t height);
  [[nodiscard]] const assets::MapDocument& map() const { return map_.document; }
  // The key of the current map's name among the texts (nameKeyOf), empty when it has none.
  [[nodiscard]] const std::string& mapNameKey() const { return mapNameKey_; }
  // The key of a map's name among the texts (mapNameKeyOf with the scene's map table).
  [[nodiscard]] std::string nameKeyOf(std::string_view mapId) const;
  // Grows by one on every map entered, so the app notices a change (minimap, autotests).
  [[nodiscard]] std::uint32_t mapSerial() const { return mapSerial_; }
  // How the map on screen was entered: the exit (none when entered at a place, as a loaded game is)
  // and the collision value of the map change that led there (0 when none did).
  struct MapArrival {
    std::optional<std::int32_t> exit;
    std::int32_t trigger = 0;
    // The arrival section of the script's warp the field took here (MapChange::arrivalSection).
    std::optional<std::int32_t> section = std::nullopt;
  };
  [[nodiscard]] const MapArrival& mapArrival() const { return arrival_; }
  [[nodiscard]] const std::optional<MapChangeTiming>& lastMapChange() const { return lastChange_; }

private:
  // A character drawn from the game pack's models/<name>.yaml.
  struct Actor {
    assets::CharacterModel character;
    std::unique_ptr<assets::ModelData> model;
    render::ModelHandle handle;
    std::unique_ptr<animation::AnimationPlayer> player;
    scene::Entity entity{};
    // The ground speeds of field/rules for walk and run, which the clips are played to match.
    float walkSpeed = 0.0F;
    float runSpeed = 0.0F;
    std::optional<scene::Motion> motion;
    // The clip the motion plays.
    std::optional<std::uint32_t> motionClip;
    // The clip a script plays on it (game::field::ScriptedActor), while it plays one.
    std::optional<std::uint32_t> scriptedClip;
    std::uint32_t scriptedStarts = 0;
    // A clip that replaces the motion's (setPlayerClip).
    std::optional<std::uint32_t> heldClip;
    // The battle's hold on it (holdFighter), and the slot it was held by.
    std::optional<FighterFigure> fighter;
    std::optional<std::int32_t> fighterSlot;
    // Where smooth motion draws it while held: gliding between the battle's frames, its clip
    // between the ticks.
    PoseGlide fighterGlide{};
    ClipTween clipTween{};
    // Whether it showed on screen when the battle took it: a battle does not run the field's
    // ticks that work out isOnScreen, so its fighters keep that value (playClipSounds).
    bool shownWhenHeld = false;
    // The slot of its own species bank (stats.current.vabId), where its clips' bank 4 sounds play.
    std::int64_t soundSlot = 0;
    // How the chibi style draws it (chibi_style.hpp), and whether its model is the original
    // game's, which the style leaves as it is.
    animation::ChibiRig chibi{};
    bool originalModel = true;
    // The partner made with clips of another species' skeleton (animations/partner_clips): its
    // technique effects name that species' joints, and they go on these of its own.
    std::map<std::int32_t, std::int32_t> effectJoints{};
  };

  // The battle's hold on it ends where it stands; false when it held none.
  bool letGo(Actor& actor);
  // A co-op ally that ran off (FighterFigure::ranOff): let go, and drawn again only where its
  // player is.
  void letGoRanOff(Actor& actor, std::optional<std::int32_t> npc);
  // Behind the game menu: the actor's idle clip from its start, played on by `seconds`
  // (setPartnerIdling; FieldClock::MenuRest).
  void restOnIdle(Actor& actor, double seconds);
  // anim.c: animateEntityTexture: steps the original's frame count by `seconds` and puts the
  // frame's flame strip on every flame species shown (flame_texture.hpp).
  void advanceFlames(double seconds);
  void flickerFlames(const Actor& actor, std::uint32_t strip);
  // The background pixel the map's camera centres on (FieldCameraFollow), and the field told where
  // that is on the ground; nothing without a map.
  [[nodiscard]] std::optional<glm::vec2> followPixel(glm::vec3 player, bool following);

  // A point in the space of one of an actor's model nodes (the original's object index), in
  // original axes and units, in the world; nothing if the node is no joint of the skin.
  // The joint matrices an actor is drawn with: its pose's, or the chibi style's.
  [[nodiscard]] std::span<const glm::mat4> drawnJoints(const Actor& actor) const;
  // Where an actor stands and faces: its transform's, or, while update draws a held fighter with
  // smooth motion, its glide's.
  [[nodiscard]] scene::Pose heldPlace(const Actor& actor) const;
  // Where to draw an entity between two ticks: a held fighter's glide while update draws with
  // smooth motion, else Field::drawnPose.
  [[nodiscard]] scene::Pose drawnPose(scene::Entity entity, float alpha) const;
  [[nodiscard]] std::optional<glm::vec3> nodePoint(const Actor& actor, std::uint32_t node,
                                                   glm::vec3 offset) const;

  // Gives the model renderer the map camera once the background drawer has sized it to the frame.
  class CameraSync final : public render::Drawer {
  public:
    explicit CameraSync(FieldScene& owner) : owner_(&owner) {}
    void prepare(render::PrepareContext& context) override;
    void draw(render::DrawContext& /*context*/) override {}

  private:
    FieldScene* owner_;
  };

  explicit FieldScene(const assets::VirtualFileSystem& files);

  // What loading a character does with an animation whose clip the model lacks: the player needs
  // them all; the partner plays another of its own instead (partner_clip_fallbacks.hpp, for the
  // enemies' and characters' models the developer's evolve gives it); an NPC is drawn with the
  // clips it has, as the original draws any species on a map.
  enum class MissingClips : std::uint8_t { Refuse, StandIn, Drop };

  // Loads a character; `otherModel` draws it with another model than its document's, with the same
  // animations. The partner (StandIn) drawn as `species` first gets the partner clips its recipe
  // makes (addPartnerClips), then the stand-ins for the rest.
  core::Result<std::unique_ptr<Actor>>
  loadActor(std::string_view characterId, scene::Entity entity,
            const game::field::MoverRules& rules,
            const std::optional<assets::AssetId>& otherModel = std::nullopt,
            MissingClips missingClips = MissingClips::Refuse, const ClipStandIns& standIns = {},
            std::string_view species = {});
  // Makes the partner clips of the game pack's recipe for `species` in its model, if it has one
  // (animations/partner_clips.yaml; clip_synthesis.hpp), and returns the effect joints the
  // technique effects use; nothing made, logged, when the book, the donor or the recipe fails.
  std::map<std::int32_t, std::int32_t> addPartnerClips(std::string_view species,
                                                       assets::ModelData& model);
  core::Result<void> enterMap(const std::string& mapId, std::int32_t exit,
                              std::optional<assets::SpawnPoint> at = std::nullopt,
                              std::optional<assets::SpawnPoint> partnerAt = std::nullopt);
  // Enters the map again where the player and the partner stand, without a fade.
  core::Result<void> enterWhereTheyStand(const std::string& mapId);
  // The map shown read again with the preview's patch, if any, and its collision put in place.
  core::Result<void> swapCollision(const std::string& mapId);
  void animate(Actor& actor, double seconds);
  // Plays the sounds the actor's clip just ran through (attachSound).
  void playClipSounds(const Actor& actor);
  // map.c: entityIsOffScreen(entity, 320, 240) == 0: a corner of the box the actor's species makes
  // around it shows in the window.
  [[nodiscard]] bool onScreen(const Actor& actor) const;
  // Plays the clip a script picked for the actor; false when it has none.
  bool animateScripted(Actor& actor, double seconds);
  // Plays the clip the battle holds the actor in; false when it holds none
  // (field_scene_fighters.cpp).
  bool animateFighter(Actor& actor) const;
  [[nodiscard]] Actor* fighterActor(std::optional<std::int32_t> npc) const;
  // The player's, the partner's or a map NPC's actor, or none.
  [[nodiscard]] const Actor* actorOfEntity(scene::Entity entity) const;
  // field_scene_effects.cpp: the effects' textures (by move and palette) and models.
  struct EffectModelEntry {
    render::ModelHandle handle;
    std::size_t joints = 0;
  };
  std::optional<std::size_t> effectTexture(const std::string& move, std::int32_t palette,
                                           const game::battle::EffectPalettes& palettes);
  // A paletted image of the content (its asset id without the extension, e.g.
  // texture/etcdat/defeff) with a row of its CLUT, as a billboard texture.
  std::optional<std::size_t>
  sheetTexture(const std::string& image, std::int32_t palette,
               const game::battle::EffectPaletteRow* rewritten = nullptr);
  // One white texel, for the effects' flat-coloured lines.
  std::optional<std::size_t> plainTexture();
  // The flashes' glow: SPOT256's quarter at `u`, mirrored into the whole glow.
  std::optional<std::size_t> flashTexture(std::int32_t u);
  const EffectModelEntry* effectModel(const std::string& move,
                                      const game::battle::EffectPalettes& palettes);
  std::set<std::int32_t> repaintEffectModel(const std::string& move,
                                            const game::battle::EffectPalettes& palettes,
                                            assets::ModelData& data) const;
  void addEffectBillboards(std::vector<render::MapBillboard>& billboards);
  void addEffectStreak(const game::battle::EffectStreak& streak,
                       std::vector<render::MapBillboard>& billboards);
  void addEffectCloud(const game::battle::EffectCloud& cloud,
                      std::vector<render::MapBillboard>& billboards);
  void addEffectFlash(const game::battle::EffectFlash& flash,
                      std::vector<render::MapBillboard>& billboards);
  void submitEffectModels();
  // field_scene_status.cpp: the status visuals' images (by palette) and models. A skin's pack
  // may hold an image larger than the original's: `texelScale` of its texels make one of the
  // original's.
  struct StatusTexture {
    std::size_t texture = 0;
    float texelScale = 1.0F;
  };
  std::optional<StatusTexture> statusTexture(std::string_view image, std::int32_t palette);
  const EffectModelEntry* statusModel(std::string_view model);
  // The model with the images of its materials on CLUT row `row` drawn with the palette `palette`
  // of `image` instead (buff_model.c: morphBuffModel points DEFEFF's disk at another row).
  const EffectModelEntry* repaintedStatusModel(std::string_view model, std::uint32_t row,
                                               std::string_view image, std::int32_t palette);
  void addStatusBillboards(std::vector<render::MapBillboard>& billboards);
  // field_scene_battle_visuals.cpp: the finisher's aura, the item burst, the stat disk and the
  // cure's rings (game::battle::StatusVisuals): their models, glows and the sparks and trails as
  // scene primitives.
  void submitBattleVisualModels();
  void addBattleVisualBillboards(std::vector<render::MapBillboard>& billboards);
  void addBattleVisualPrims(std::vector<ScenePrim>& prims);
  // battle_effect.c: BTL_renderAuraProjectile: the flattened fighters' shots.
  void addFlattenedShotPrims(std::vector<ScenePrim>& prims);
  // A flattened fighter's paper sprite (model.c: renderFlatDigimon).
  void addFlatFighterBillboards(std::vector<render::MapBillboard>& billboards);
  void submitStatusModels();
  // Where a fighter's status visuals hang: its actor's position (world axes), the point of its
  // species' CONDITION_FX_OFFSETS (translateConditionFXToEntity; the top of the body without one)
  // and its body.
  struct StatusAnchor {
    glm::vec3 feet{0.0F};
    glm::vec3 condition{0.0F};
    StatusBody body;
  };
  [[nodiscard]] std::optional<StatusAnchor> statusAnchor(std::size_t fighter) const;
  // The status visuals of the battle's last frame while update draws between it and this one
  // (smooth motion); null otherwise, when each is drawn as its frame has it.
  [[nodiscard]] const game::battle::StatusVisuals* lastStatusFrame() const;
  // field_scene_effect_prims.cpp: what the effects draw as the original's own primitives (screen
  // layers, ribbons), as scene primitives with their own textures: a move's texture with a palette
  // row, its texels with STP alone, those without alone, or all opaque (the console mixes only
  // STP).
  enum class TexelPart : std::uint8_t { All, SemiTransparent, Solid };
  struct PrimTexture {
    rhi::TextureId id{};
    glm::vec2 size{1.0F};
  };
  std::optional<PrimTexture> effectPrimTexture(const std::string& move, std::int32_t palette,
                                               TexelPart part,
                                               const game::battle::EffectPalettes& palettes);
  void addEffectPrims(std::vector<ScenePrim>& prims);
  void animatePartnerClip(double seconds);
  void releasePartnerClipOnce();
  // The partner's animation for its motion (partner.c: partnerTickWalking).
  // The partner while the field's follow moves it: the clip it picked; false when something
  // else moves it. `followed`: whether the follow drew the partner's last frame too.
  bool animateFollowingPartner(Actor& actor, double seconds, bool followed);
  // What the partner's conditions and happiness say to the field's follow.
  [[nodiscard]] game::field::PartnerMood partnerMood() const;
  game::partner::FieldAnimation partnerAnimation(const Actor& actor, scene::Motion motion,
                                                 double seconds);
  // How an actor is drawn besides its pose: its size, its tint, its palette lifted toward white and
  // the bones left out (a bit each).
  struct Look {
    glm::vec3 scale{1.0F};
    glm::vec4 tint{1.0F};
    glm::vec3 lift{0.0F};
    std::uint64_t hiddenBones = 0;
    bool additive = false;
  };
  void submit(const Actor& actor, float alpha, const Look& look);
  // Places the map's 3D objects in the field and loads their models (map.c: loadMap, loadDoors).
  void placeMapObjects(const assets::MapEntry* entry);
  // Draws them (map_object.c: renderDoors).
  void submitMapObjects();
  void submitProps();
  // FieldStage::shownProps, while the scenery is hidden.
  void submitStageProps();
  void followClock();
  void applyLighting();
  // The map's NPCs drawn as their species with models/partner's animations (field_scene_npcs.cpp):
  // loaded when the story puts one on the map, dropped when it goes.
  void followNpcs();
  // Drops the actors of the NPCs that left the map since (gone_actors.hpp).
  void forgetGoneNpcs();
  // The map's signs: what the language and the option want now, painted into `images` (copies of
  // signsOriginal_), and the map shown brought to it when they change.
  [[nodiscard]] std::string signsKey() const;
  void paintSigns(assets::MapImages& images);
  void followSigns();
  void drawNpcs(double animationSeconds, float alpha);
  // The models standing in for the map's sprite characters (field_scene_sprite_characters.cpp):
  // loaded on entering a map with the setting on, drawn while their sprites would show.
  void standInSpriteCharacters(std::string_view mapId);
  void drawSpriteCharacters(double animationSeconds);
  // FieldStage::shownNpc, while the scenery is hidden.
  void drawShownNpc(double animationSeconds, float alpha);
  // The ground items' billboards (field_scene_ground_items.cpp).
  void drawGroundItems();
  std::optional<std::size_t> groundItemTexture(std::optional<std::uint8_t> palette);
  // The characters' shadows under the models (drop_shadow.c: renderDropShadow), with the sun's
  // when the option wants it.
  void drawShadows(float alpha);
  // The light and colour pass's tint, lights and grade for this frame.
  void gradeScene(double frameSeconds);

  // The partner as a scene's effects see it (field_scene_partner_body.cpp).
  class PartnerBody final : public EvolutionBody {
  public:
    explicit PartnerBody(FieldScene& owner) : owner_(&owner) {}
    [[nodiscard]] std::optional<glm::vec3> bonePoint(std::uint32_t bone) const override;
    [[nodiscard]] std::vector<BodyFace> boneFaces(std::uint32_t bone) const override;
    [[nodiscard]] std::uint32_t boneCount() const override;

  private:
    // The partner's model to world (its place, facing and the stage's scale).
    [[nodiscard]] glm::mat4 world() const;
    FieldScene* owner_;
  };
  // The partner model's images as textures, made when a scene first asks.
  rhi::TextureId partnerImage(std::uint32_t image);
  // A model's image from a cache of one model's textures (`of`, `textures`), made when first asked;
  // the cache drops the textures of the model it held before.
  rhi::TextureId cachedModelImage(const assets::ModelData& model, std::uint32_t image,
                                  const assets::ModelData*& of,
                                  std::vector<std::optional<rhi::TextureId>>& textures);
  // The tint of everything but the partner (FieldStage::sceneryDarkness).
  [[nodiscard]] glm::vec4 sceneryTint() const;

  const assets::VirtualFileSystem* files_;
  render::Renderer* renderer_ = nullptr;
  std::unique_ptr<render::MapRenderer> mapRenderer_;
  signs::MapSigns signs_{*files_};
  // The map shown as its files have it, its sprites, and the key of the signs painted into it.
  std::string signsMap_;
  assets::MapImages signsOriginal_;
  assets::MapObjects signsObjects_;
  std::string signsKey_;
  bool translatedSigns_ = true;
  ChibiMode chibiMode_ = ChibiMode::External;
  ChibiStyleData chibiStyle_;
  // Scratch for the matrices drawn with the chibi style.
  mutable ChibiJoints chibiJoints_;
  std::unique_ptr<render::ModelRenderer> models_;
  std::unique_ptr<ScenePrimDrawer> primDrawer_;
  PartnerBody partnerBody_{*this};
  // The partner model whose images partnerTextures_ holds, and the textures by image.
  const assets::ModelData* partnerTexturesOf_ = nullptr;
  std::vector<std::optional<rhi::TextureId>> partnerTextures_;
  // The same for the NPC a scene draws as wireframe (npcFaces).
  const assets::ModelData* npcTexturesOf_ = nullptr;
  std::vector<std::optional<rhi::TextureId>> npcTextures_;
  std::map<std::string, std::optional<rhi::TextureId>, std::less<>> sceneImages_;
  std::vector<ShotSprite> flattenedShots_;
  FieldEffects fieldEffects_{FieldEffectsSeed};
  ObjectSmoke objectSmoke_{FieldEffectsSeed};
  double objectSmokeSeconds_ = 0.0;
  void advanceObjectSmoke(double seconds);
  std::optional<std::pair<std::uint32_t, glm::vec3>> partnerConditionPoint_;
  // The effects' frame as the last update drew it.
  [[nodiscard]] std::vector<ScenePrim> drawEffects();
  [[nodiscard]] FieldBattleParticles battleParticles() const;
  std::map<std::string, std::optional<std::vector<std::vector<BodyFace>>>, std::less<>>
      sceneModels_;
  CameraSync cameraSync_{*this};
  std::array<render::Drawer*, 8> drawers_{};
  // The drawers while a scene hides the scenery: the models and the scene's primitives only.
  std::array<render::Drawer*, 4> stageDrawers_{};
  FieldStage stage_;
  // The partner's scene clip, and whether its actor plays it already (a new model's does not).
  std::optional<std::uint32_t> partnerClip_;
  std::uint32_t partnerClipStarts_ = 0;
  bool partnerClipStarted_ = false;
  bool partnerClipPlays_ = false;
  bool partnerClipMoves_ = false;
  // Where the partner stood when a clip played once started (playPartnerClipOnce).
  std::optional<glm::vec3> partnerClipOnceAt_;
  // What the partner shows while something else than the field's follow moves it (a care walk,
  // making room; partner.c: partnerTickWalking): the motion it last had, the clip it walks or
  // stands with, the gesture under way, how long it has stood (STOP_DISTANCE_TIMER) and how many
  // plays of its idle clip it stands before the gesture (EMOTION_ANIM_TIMEOUT).
  struct PartnerLook {
    std::optional<scene::Motion> motion;
    game::partner::FieldAnimation base = game::partner::FieldAnimation::Idle;
    std::optional<game::partner::FieldAnimation> gesture;
    double standingSeconds = 0.0;
    std::int32_t idlePlays = 1;
  };
  PartnerLook partnerLook_;
  game::partner::Conditions partnerConditions_;
  std::int32_t partnerHappiness_ = 0;
  // The original rolls the wait with randomLimit; any sequence will do.
  ruleset::Random gestureRandom_{0};
  // The start count of the follow's clip the partner plays.
  std::uint32_t partnerFollowStarts_ = 0;
  // Whether the follow drew the partner's last frame.
  bool partnerFollowDrawn_ = false;
  // Whether the player's held clip is a scene's (playPlayerSceneClip), which runs while paused.
  bool playerSceneClip_ = false;
  std::uint32_t playerClipStarts_ = 0;

  scene::World world_;
  std::unique_ptr<game::field::Field> field_;
  std::optional<assets::MapTable> mapTable_;
  // The time of day shown, from the field's clock, and whether the current map ignores it.
  render::TimeOfDay time_ = render::TimeOfDay::Day;
  // The field rules' hours and light scales.
  render::TimeOfDaySchedule schedule_;
  const ruleset::GameClock* clock_ = nullptr;
  std::int32_t clockHour_ = 0;
  bool fixedTime_ = false;
  bool sharedClock_ = false;
  // The map's own lights, and how long until the time of day's change reaches them: the original
  // switches them when the palette fade ends.
  render::ModelLighting mapLighting_;
  double lightingDelay_ = 0.0;
  // What the camera centres on; it stays put during a map change's walk-out.
  std::optional<glm::vec3> cameraFocus_;
  bool cameraHeld_ = false;
  FieldCameraFollow cameraFollow_;
  render::MapSceneData map_;
  std::optional<MapPreview> preview_;
  std::string mapNameKey_;
  std::uint32_t mapSerial_ = 0;
  MapArrival arrival_;
  std::vector<render::MapMarker> extraMarkers_;
  std::vector<GroundItemSprite> groundItems_;
  GraphicsOptions graphics_;
  std::unique_ptr<render::SceneGrade> grade_;
  // field/lights, and the lights of the map shown as this frame lights them.
  render::MapLightTable mapLights_;
  // field/sprite_characters, and the models standing in for the map's (one per character, none for
  // a species whose model could not load).
  SpriteCharacterTable spriteCharacterTable_;
  struct StandIn {
    SpriteCharacter character;
    std::unique_ptr<Actor> actor;
  };
  std::vector<StandIn> standIns_;
  bool modelCharacters_ = true;
  std::vector<render::BackgroundLight> shownLights_;
  // Real seconds for the lights' flicker; nothing in the game reads them.
  double lightSeconds_ = 0.0;
  // Whether the map shown follows the time of day (palettes per time, no fixed time).
  bool outdoor_ = false;
  std::optional<HeldItemSprite> heldItem_;
  std::optional<FlyingItemSprite> flyingItem_;
  PoseGlide flyingGlide_;
  // The billboard textures of the items' image by palette, and of the shadow (nullopt as the key),
  // or nothing for one that failed to load.
  std::map<std::optional<std::uint8_t>, std::optional<std::size_t>> groundItemTextures_;
  // What the effects drew on the battle's last two frames, the frame's number and the time since
  // it began, and what update draws (the last frame's, or a glide to it with smooth motion).
  std::vector<SceneEffect> effectsFrom_;
  std::vector<SceneEffect> effectsTo_;
  std::uint64_t effectsFrame_ = 0;
  double effectsSeconds_ = BattleFrameSeconds;
  std::vector<SceneEffect> effects_;
  // While update draws: how far past the last tick it draws (alpha times the tick), for the held
  // fighters' glides; nothing outside it, where the battle's logic reads their frame's places.
  std::optional<double> drawAhead_;
  double tickSeconds_ = 0.0;
  // The same as a fraction of the tick (the loop's alpha).
  float drawAlpha_ = 0.0F;
  bool mapLayerHidden_ = false;
  std::map<std::tuple<std::string, std::int32_t, std::optional<game::battle::EffectPaletteRow>>,
           std::optional<std::size_t>>
      effectTextures_;
  std::optional<std::optional<std::size_t>> plainTexture_;
  std::map<std::int32_t, std::optional<std::size_t>> flashTextures_;
  std::map<std::tuple<std::string, std::int32_t, TexelPart,
                      std::optional<game::battle::EffectPaletteRow>>,
           std::optional<PrimTexture>>
      effectPrimTextures_;
  std::map<std::pair<std::string, game::battle::EffectPalettes>, std::optional<EffectModelEntry>>
      effectModels_;
  // The CLUT rows of the effect's texture its model's materials read, by move.
  std::map<std::string, std::set<std::int32_t>, std::less<>> effectModelRows_;
  std::optional<game::battle::StatusVisuals> statusVisuals_;
  std::vector<StatusBody> statusBodies_;
  std::optional<game::battle::HitParticles> hitParticles_;
  // The status visuals and the hit particles of the battle's last frame, the time since this
  // frame began, and how far update draws from them to this frame's (1: this frame's, as the
  // original; less only with smooth motion).
  std::optional<game::battle::StatusVisuals> statusVisualsFrom_;
  std::optional<game::battle::HitParticles> hitParticlesFrom_;
  double visualsSeconds_ = BattleFrameSeconds;
  float visualsProgress_ = 1.0F;
  std::map<std::pair<std::string, std::int32_t>, std::optional<StatusTexture>, std::less<>>
      statusTextures_;
  std::map<std::string, std::optional<EffectModelEntry>, std::less<>> statusModels_;
  std::optional<MapChangeTiming> lastChange_;
  // PLAYTIME_FRAMES for the flames (advanceFlames) and the time toward its next frame.
  std::uint64_t flameFrame_ = 0;
  double flameSeconds_ = 0.0;
  std::unique_ptr<Actor> playerActor_;
  std::unique_ptr<Actor> partnerActor_;
  // A remote partner drawn at its species' size: a guest's on the host (a field body that follows
  // that guest), the others' on a guest (from snapshots).
  struct CoopPartner {
    std::unique_ptr<Actor> actor;
    std::string species;
    std::string failedSpecies;
    float scale = 1.0F;
    bool shown = false;
  };
  // Another player of a co-op game: a field body on the host (its guests), drawn only on a guest
  // (the host and the other guests).
  struct CoopBody {
    std::unique_ptr<Actor> player;
    CoopPartner partner;
    bool fieldBody = false;
    bool shown = false;
    // Its clip runs while the field waits (playCoopPlayerClip).
    bool sceneClip = false;
  };
  core::Result<void> addCoopGuestPlayer(game::field::PlayerId id, CoopBody& body);
  void placeCoopProxy(scene::Entity entity, const game::field::CharacterState& state,
                      std::optional<game::field::PlayedClip> clip);
  core::Result<void> loadCoopPartner(CoopPartner& partner, scene::Entity entity,
                                     std::string_view species);
  // The partner drawn for co-op player `id`, if this scene has that player.
  [[nodiscard]] CoopPartner* coopPartnerOf(game::field::PlayerId id);
  [[nodiscard]] const CoopPartner* coopPartnerOf(game::field::PlayerId id) const;
  std::map<game::field::PlayerId, CoopBody> coopBodies_;
  // Where moveCoopSelf puts the player on the map it changes to.
  struct CoopArrival {
    std::string map;
    assets::SpawnPoint at;
    bool beside = false;
  };
  std::optional<CoopArrival> coopArrival_;
  // The field rules' partner mover, for a partner loaded again with another species' model.
  game::field::MoverRules partnerMover_;
  std::function<float(std::string_view)> speciesRadius_;
  std::function<ClipStandIns(std::string_view)> speciesClips_;
  // The game pack's partner clip recipes, read on the first partner that needs them; nothing when
  // the pack has none or they do not read.
  std::optional<std::optional<assets::PartnerClipBook>> partnerClipBook_;
  std::function<float(std::string_view)> speciesScale_;
  std::function<std::string(std::string_view)> drawnSpecies_;
  MapNpcsHook mapNpcs_;
  // The partner species' size (attachSpeciesScale), times the scenes' partnerScale.
  float partnerSpeciesScale_ = 1.0F;
  game::story::SoundPort* sound_ = nullptr;
  std::function<std::optional<SpeciesBox>(std::string_view)> speciesBox_;
  std::vector<std::unique_ptr<Actor>> npcActors_;
  // addStageFighter's, by id.
  std::vector<std::pair<std::int32_t, std::unique_ptr<Actor>>> stageFighters_;
  std::optional<game::field::PlayerId> battlePartner_;
  // The actor the battle's partner is drawn on (setBattlePartner), the own partner when the chosen
  // one is not there.
  [[nodiscard]] Actor* battlePartnerActor() const;
  // The NPCs whose model could not be loaded, logged once each.
  std::vector<scene::Entity> npcsNotShown_;
  // The battle time given to the held fighters since the last update, and in this update.
  double fighterSecondsDue_ = 0.0;
  double fighterSeconds_ = 0.0;
  // The models of the map's 3D objects, by door model id.
  std::map<std::int32_t, render::ModelHandle> mapObjectModels_;
  // setProps: each model asked for, its handle once loaded (none when it failed), and the copies.
  struct PropSet {
    std::optional<render::ModelHandle> model;
    std::vector<PropPlace> places;
  };
  std::map<std::string, PropSet> props_;
  // The models showExtraToilets last drew, emptied the next time.
  std::vector<std::string> extraToiletModels_;
  std::vector<StorySprite> storySprites_;
  std::vector<scene::Entity> hiddenNpcs_;
  std::vector<ScenePrim> storyScreenPrims_;
  // The mist (overworld.c: renderMist): its layers, the original's frames drawn and the time
  // toward the next one, and its textures for this map by palette.
  std::optional<MistPalettesShown> mistShown_;
  MistLayers mist_;
  std::uint32_t mistFrames_ = 0;
  double mistSeconds_ = 0.0;
  std::map<std::int32_t, std::optional<rhi::TextureId>> mistTextures_;
  std::vector<ScenePrim> minigamePrims_;
  std::optional<glm::vec2> cameraPixel_;
  std::vector<PointQuad> pointQuads_;
  void addStorySprites(std::vector<ScenePrim>& prims);
  void addPointQuads(std::vector<ScenePrim>& prims);
  // The mist's frames since the last update and its layers (field_mist.hpp).
  void addMist(std::vector<ScenePrim>& prims, double frameSeconds, bool paused);
  [[nodiscard]] std::optional<rhi::TextureId> mistTexture(std::int32_t palette);
  void releaseMistTextures();
  // The weather (field_scene_weather.cpp): the pack's climate (none without field/weather), the
  // map's area, the look shown and its drawer.
  std::optional<game::weather::ClimateRules> climate_;
  const game::weather::ClimateArea* weatherArea_ = nullptr;
  std::uint64_t weatherSeed_ = 0;
  std::optional<game::weather::WeatherRoll> hostWeather_;
  bool weatherEnabled_ = true;
  std::optional<game::weather::WeatherKind> forcedWeather_;
  game::weather::WeatherBlend weatherBlend_;
  // The blend's look as drawn: without its fog under the map's own mist (Misty Trees), which is
  // already the original's fog and with both the field and the battles turn unreadable.
  game::weather::WeatherLook weatherShown_;
  bool seasonsEnabled_ = true;
  std::optional<game::weather::Season> forcedSeason_;
  game::weather::SeasonBlend seasonBlend_;
  double weatherSeconds_ = 0.0;
  std::unique_ptr<WeatherDrawer> weatherDrawer_;
  // The kind the weather fades to now: the area's for the game time, the forced one, or None.
  [[nodiscard]] game::weather::WeatherKind weatherTarget() const;
  // The game hour since year 0 by the clock (0 without one).
  [[nodiscard]] std::int64_t weatherHour() const;
  // The season's look the map fades to now: the area's for the season, or neutral.
  [[nodiscard]] game::weather::SeasonLook seasonTarget() const;
  // A map was entered: a map of another area (or none) shows its weather at once, one of the same
  // area keeps fading where the last one was.
  void enterWeatherArea(std::string_view mapId, bool fixedTimeOfDay);
  void updateWeather(double frameSeconds, bool paused);
};

// Where the player stands on the window, in percent (the settings field.player_x and
// field.player_y), for the original look's boxes that grow from the player (game_menu.c:
// createMenuBox and inventory.c: createInventoryView start from getEntityScreenPos(ENTITY_TABLE[0],
// 1), the player's second bone). Published as the game menu or the bag opens; the player does not
// move while either is open.
void publishPlayerPoint(ui::Ui& ui, const FieldScene& scene);

} // namespace dwe::app
