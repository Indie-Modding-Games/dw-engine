#include "scene/FieldScene.hpp"

#include <AssetsMapWarps.hpp>
#include <BattleClips.hpp>
#include <CoreLog.hpp>
#include <FieldCollisionFixes.hpp>
#include <FieldExtraToilets.hpp>
#include <FieldParts.hpp>
#include <FieldRules.hpp>
#include <FieldSceneMessages.hpp>
#include <FieldScriptWarps.hpp>
#include <MapRenderer.hpp>
#include <MapTable.hpp>
#include <ModelRenderer.hpp>
#include <RenderSceneLight.hpp>
#include <SceneComponents.hpp>
#include <SceneGrade.hpp>
#include <WeatherClimate.hpp>
#include <WeatherKinds.hpp>
#include <WeatherShelters.hpp>

#include <format>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "map/FieldRules.hpp"

namespace dwe::app {

namespace {

// The hour --time jumps the clock to: the first hour of that time of day (field rules), or for day
// the hour a new game starts at (clock rules) when it falls in the day (clock.c).
std::int32_t startHourOf(render::TimeOfDay time, const game::field::FieldRules& rules,
                         const ruleset::ClockRules& clockRules) {
  switch (time) {
  case render::TimeOfDay::Dusk:
    return rules.timeOfDay.duskStart;
  case render::TimeOfDay::Night:
    return rules.timeOfDay.nightStart;
  case render::TimeOfDay::Day:
    break;
  }
  const std::int32_t start = clockRules.start.hour;
  return render::timeOfDayAt(start, scheduleOf(rules.timeOfDay)) == render::TimeOfDay::Day
             ? start
             : rules.timeOfDay.dayStart;
}

template <typename T>
core::Result<void> take(std::unique_ptr<T>& into, core::Result<std::unique_ptr<T>> made) {
  if (!made) {
    return std::unexpected{made.error()};
  }
  into = std::move(*made);
  return {};
}

// The map, model, primitive, weather and grade renderers, and what they read once.
core::Result<void> makeRenderers(FieldCore& core, FieldParts& parts, render::Renderer& renderer,
                                 const FieldSceneDesc& desc) {
  if (auto made = take(core.mapRenderer, render::MapRenderer::create(renderer)); !made) {
    return made;
  }
  if (auto made = take(core.models, render::ModelRenderer::create(renderer)); !made) {
    return made;
  }
  core.mapRenderer->scenery().setUpscaleCache(desc.upscaleCache);
  core.models->setUpscaleCache(desc.upscaleCache);
  // Characters load mid-tick too (the NPCs a map or a script brings in, an evolution): their
  // textures are upscaled in the background, smooth until then, like the map's background, so no
  // tick waits for them (#325).
  core.models->setUpscaleInBackground(true);
  FieldLook& look = parts.look;
  if (auto made = take(core.primDrawer, ScenePrimDrawer::create(renderer)); !made) {
    return made;
  }
  if (auto made = take(core.mistDrawer, ScenePrimDrawer::create(renderer)); !made) {
    return made;
  }
  if (auto made = take(look.weatherState.weatherDrawer, WeatherDrawer::create(renderer)); !made) {
    return made;
  }
  core.renderer = &renderer;
  if (auto made = take(look.graphicsState.grade, render::SceneGrade::create(renderer)); !made) {
    return made;
  }
  look.graphicsState.mapLights = loadMapLights(*core.files);
  parts.actors.spriteStandIns.loadTable();
  parts.view.drawers.attach(*look.weatherState.weatherDrawer);
  return {};
}

void loadClimate(FieldLook& look, const assets::VirtualFileSystem& files) {
  if (auto climate = game::weather::loadClimateRules(files)) {
    look.weatherState.weatherBlend = game::weather::WeatherBlend{climate->fadeSeconds};
    look.seasonsState.seasonBlend = game::weather::SeasonBlend{climate->fadeSeconds};
    look.weatherState.climate = std::move(*climate);
  } else {
    core::logWarning("field: no weather: {}", climate.error().message);
  }
  if (auto kinds = game::weather::loadWeatherKinds(files)) {
    look.weatherState.kinds = std::move(*kinds);
  } else {
    core::logDebug("field: no custom weathers: {}", kinds.error().message);
  }
  if (auto shelters = game::weather::loadWeatherShelters(files)) {
    look.weatherState.shelters = std::move(*shelters);
  } else {
    core::logDebug("field: no weather shelters: {}", shelters.error().message);
  }
}

// Where a game starts: the desc's map, or the original's map a new game starts on, or field/warps'.
std::pair<std::string, std::int32_t>
startOf(const FieldCore& core, const game::field::FieldWarps& warps, const FieldSceneDesc& desc) {
  std::string startMap = desc.startMap.value_or(warps.startMap);
  std::int32_t startExit = desc.startMap ? desc.startExit : warps.startExit;
  if (desc.startMap || !desc.startOriginalMap) {
    return {startMap, startExit};
  }
  const assets::MapEntry* entry =
      core.mapTable ? core.mapTable->findByOriginalIndex(*desc.startOriginalMap) : nullptr;
  if (entry != nullptr && entry->hasFile()) {
    core::logDebug("[port:story] initializeMap (map.c:3936): a new game starts on screen {} "
                   "({}) at exit {}",
                   *desc.startOriginalMap, entry->id, desc.startOriginalExit);
    return {entry->id, desc.startOriginalExit};
  }
  core::logWarning("field: no map of the original with index {}; the new game starts at "
                   "field/warps' start",
                   *desc.startOriginalMap);
  return {startMap, startExit};
}

// The story's triggers, the bag and the partner, as the session keeps them; a new game's start is
// the story's (session/story_adapter.hpp).
void makeField(FieldCore& core, const game::field::FieldRules& rules,
               std::vector<game::field::ScriptWarp> scriptWarps, const FieldSceneDesc& desc) {
  const assets::VirtualFileSystem& files = *core.files;
  core.field = std::make_unique<game::field::Field>(
      core.world, rules,
      game::field::ScriptWarpSetup{.warps = std::move(scriptWarps),
                                   .facts = desc.facts,
                                   .writeTrigger = desc.writeTrigger,
                                   .unknownPolicy = game::field::VanillaUnknownPolicy,
                                   .explore = desc.explore,
                                   .hasMap = [&files](std::string_view map) {
                                     const auto id = assets::mapDataId(map);
                                     return id && files.resolve(*id) != nullptr;
                                   }});
  core.field->stage().figures().setStore(desc.figures);
  loadFieldExtrasInto(*core.field, files);
}

void setClock(TimeOfDayLightState& light, const game::field::FieldRules& rules,
              const FieldSceneDesc& desc) {
  light.schedule = scheduleOf(rules.timeOfDay);
  light.clock = desc.clock;
  if (desc.time) {
    static_cast<void>(desc.clock->jumpTo(startHourOf(*desc.time, rules, desc.clock->rules()), 0));
  }
}

// The player and the partner, and what the field asks of the partner.
core::Result<void> loadCharacters(FieldCore& core, FieldCast& cast, FieldActors& actors,
                                  const game::field::FieldRules& rules) {
  actors.actorPosesState.chibiStyle = loadChibiStyleData(*core.files);
  game::field::Field& field = *core.field;
  auto player = actors.speciesModels.loadPlayer(field.actors().host().entity(), rules.player);
  if (!player) {
    return std::unexpected{player.error()};
  }
  cast.playerActor = std::move(*player);
  // A script's clip carries the player by its root motion (Field::moveByClip).
  core.world.registry().emplace_or_replace<game::field::CharacterClipMotions>(
      field.actors().host().entity(),
      std::make_shared<const assets::ClipMotions>(battleClipsOf(*cast.playerActor->model)));
  auto partner = actors.speciesModels.loadActor(PartnerCharacter, field.actors().partner().entity(),
                                                rules.partner.mover);
  if (!partner) {
    return std::unexpected{partner.error()};
  }
  cast.partnerActor = std::move(*partner);
  actors.speciesModelsState.partnerMover = rules.partner.mover;
  // The partner walks by its clips' root motion (anim.c: applyRootMomentum) and waits a random
  // number of idle plays before its gesture (partner.c: randomLimit).
  field.actors().partner().setClips(battleClipsOf(*cast.partnerActor->model));
  field.actors().partner().cues().setRandom(
      [&look = actors.partnerFollowLookState](std::int32_t limit) {
        return look.gestureRandom.below(limit);
      });
  field.actors().partner().cues().setMood(actors.partnerFollowLook.partnerMood());
  field.actors().partner().cues().setOffScreenTest(
      [&sounds = actors.clipSounds](glm::vec3 point) { return sounds.offScreen(point); });
  return {};
}

} // namespace

FieldScene::FieldScene(const assets::VirtualFileSystem& files)
    : core_{files}, cast_{core_}, parts_{std::make_unique<FieldParts>(core_, cast_)} {}

FieldScene::~FieldScene() = default;

core::Result<std::unique_ptr<FieldScene>> FieldScene::create(render::Renderer& renderer,
                                                             const assets::VirtualFileSystem& files,
                                                             const FieldSceneDesc& desc) {
  if (desc.clock == nullptr) {
    return core::fail(std::string{messages::NoGameClock});
  }
  std::unique_ptr<FieldScene> scene{new FieldScene{files}};
  scene->core_.drawnClips = desc.drawnClips;
  FieldParts& parts = *scene->parts_;
  if (auto made = makeRenderers(scene->core_, parts, renderer, desc); !made) {
    return std::unexpected{made.error()};
  }
  auto rules = game::field::loadFieldRules(files);
  if (!rules) {
    return core::fail(std::format("field/rules: {}", rules.error().message));
  }
  loadClimate(parts.look, files);
  auto warps = game::field::loadFieldWarps(files);
  if (!warps) {
    return core::fail(std::format("field/warps: {}", warps.error().message));
  }
  if (auto table = assets::loadMapTable(files)) {
    scene->core_.mapTable = std::move(*table);
  } else {
    core::logWarning("field: no map table ({}); maps show their ids", table.error().message);
  }
  auto scriptWarps = game::field::loadScriptWarps(files);
  if (!scriptWarps) {
    return core::fail(std::format("field/script_warps: {}", scriptWarps.error().message));
  }
  const auto [startMap, startExit] = startOf(scene->core_, *warps, desc);
  makeField(scene->core_, *rules, std::move(*scriptWarps), desc);
  setClock(parts.look.timeOfDayLightState, *rules, desc);
  if (auto loaded = loadCharacters(scene->core_, scene->cast_, parts.actors, *rules); !loaded) {
    return std::unexpected{loaded.error()};
  }
  const std::optional<assets::SpawnPoint> startAt = desc.startMap ? desc.startAt : std::nullopt;
  scene->core_.shown.shortOfMemory = desc.shortOfMemory;
  scene->core_.readAhead.allow(!desc.shortOfMemory);
  parts.maps.mapEntry.setArt(desc.mapArt);
  if (auto entered = parts.maps.mapEntry.enterMap(startMap, startExit, startAt,
                                                  startAt ? desc.startPartnerAt : std::nullopt);
      !entered) {
    return std::unexpected{entered.error()};
  }
  // main.c: main: fadeFromBlack(0x28) once the first map is in, with the player free: after
  // initializeMap for a new game, after initializeLoadedMap for a loaded one.
  scene->core_.field->transition().startPlay();
  return scene;
}

void FieldScene::tick(const game::field::FieldInput& input,
                      std::span<const GuestFieldIntent> guests, float seconds) {
  core_.field->actors().host().setInput(input);
  for (const GuestFieldIntent& guest : guests) {
    (void)core_.field->actors().guests().setInput(guest.id, guest.input);
  }
  core_.field->tick(seconds);
  // The original's object list ticks the effects once a frame with the field.
  parts_->overlays.fxState.fieldEffects.advance(seconds,
                                                core_.field->rules().transition.frameSeconds);
}

void FieldScene::finishTick() {
  parts_->look.timeOfDayLight.followClock();
  readAhead(core_);
  if (auto change = core_.field->transition().takeMapChange()) {
    const std::optional<CoopArrival> coop = parts_->coop.coopViews.claimArrival(change->map);
    const std::optional<assets::SpawnPoint> at = coop ? std::optional{coop->at} : std::nullopt;
    if (auto entered = parts_->maps.mapEntry.enterMap(change->map, change->exit, at); !entered) {
      // The field waits for a map that never comes: say why, once.
      core::logError("field: {}", entered.error().message);
    } else {
      if (coop && coop->beside) {
        core_.field->actors().spacing().placePlayerWithPartner(
            core_.field->actors().spacing().spotBeside(*at));
      }
      core_.shown.arrival.trigger = change->trigger;
      core_.shown.arrival.section = change->arrivalSection;
    }
  }
  parts_->actors.mapNpcActors.followNpcs();
  parts_->maps.booths.follow();
}

void FieldScene::setStage(const FieldStage& stage) {
  const bool relight = stage.lighting.has_value() || core_.stage.lighting.has_value();
  core_.stage = stage;
  core_.mapRenderer->view().setStageCamera(core_.stage.view);
  if (relight) {
    parts_->look.timeOfDayLight.applyLighting();
  }
}

} // namespace dwe::app
