#include "flow/new_game/InterviewScene.hpp"

#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/content_id.hpp>
#include <dwe/assets/map_document.hpp>
#include <dwe/core/log.hpp>
#include <dwe/core/math.hpp>
#include <dwe/render/camera.hpp>

#include <glm/ext/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>

#include <cmath>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::app {
namespace {

// The original's screen is 240 lines tall; a projection distance over half of it gives the field
// of view.
constexpr float ScreenHalfLines = 120.0F;
constexpr float NearPlane = 10.0F;
constexpr float FarPlane = 20000.0F;
constexpr std::string_view SpeciesModelFolder = "digimon/";
constexpr std::string_view SpeciesModelName = "/model";

// new_game.c: loadNewGameScene: three flat lights (where they travel, in the original's axes, and
// 8-bit colours where 256 is full) and the ambient 0x800, half of the GTE's 4096; as the field's
// map lights (field_scene.cpp: mapLighting).
render::ModelLighting sceneLighting() {
  constexpr float FullColor = 256.0F;
  constexpr float Ambient = 0.5F;
  constexpr float Side = 30.0F;
  constexpr float Down = 100.0F;
  constexpr float First = 64.0F;
  constexpr float Second = 40.0F;
  constexpr float Third = 38.0F;
  const auto light = [](glm::vec3 direction, float color) {
    return render::DirectionalLight{.direction = core::fromOriginalAxes(direction),
                                    .color = glm::vec3{color / FullColor}};
  };
  return {.lights = {light({Side, Down, Side}, First), light({-Side, Down, 0.0F}, Second),
                     light({0.0F, Down, -Side}, Third)},
          .ambient = glm::vec3{Ambient}};
}

core::Result<assets::ModelData> hostModel(const assets::VirtualFileSystem& files,
                                          const InterviewHost& host) {
  std::string modelName{SpeciesModelFolder};
  modelName.append(assets::contentAssetPath(host.species)).append(SpeciesModelName);
  auto id = assets::AssetId::parse(modelName);
  if (!id) {
    return std::unexpected{id.error()};
  }
  return assets::loadModel(files, *id);
}

} // namespace

core::Result<InterviewScene>
InterviewScene::create(render::Renderer& renderer, const assets::VirtualFileSystem& files,
                       const NewGameSceneRules& rules,
                       const std::function<void(render::ModelRenderer&)>& prepareModels) {
  auto models = render::ModelRenderer::create(renderer);
  if (!models) {
    return std::unexpected{models.error()};
  }
  if (prepareModels) {
    prepareModels(**models);
  }
  auto model = hostModel(files, rules.host);
  if (!model) {
    return std::unexpected{model.error()};
  }
  auto data = std::make_unique<assets::ModelData>(std::move(*model));
  auto player = std::make_unique<animation::AnimationPlayer>(*data);
  Host host{.rules = rules.host,
            .model = std::move(data),
            .handle = {},
            .player = std::move(player),
            .position = core::fromOriginalAxes(rules.host.position),
            .yaw = assets::yawFromOriginal(rules.host.yaw)};
  InterviewScene scene{std::move(*models),
                       std::move(host),
                       {.distance = rules.cameraDistance,
                        .projection = rules.cameraProjection,
                        .centreLine = rules.cameraCentreLine}};
  auto handle = scene.models_->add(*scene.host_.model);
  if (!handle) {
    return std::unexpected{handle.error()};
  }
  scene.host_.handle = *handle;
  return scene;
}

InterviewScene::InterviewScene(std::unique_ptr<render::ModelRenderer> models, Host host,
                               Camera camera)
    : models_(std::move(models)), host_(std::move(host)), camera_(camera) {
  drawers_ = {&models_->opaque(), &models_->translucent()};
  models_->setLighting(sceneLighting());
  const InterviewHost& rules = host_.rules;
  // new_game.c: loadNewGameScene: the host walks in with its first clip, turned away.
  if (!host_.player->play(rules.clip)) {
    core::logWarning("new game scene: {} has no clip {}", rules.species, rules.clip);
  }
  core::logDebug("[port:story] loadNewGameScene (new_game.c:44): {} at ({}, {}, {}), rotation {}, "
                 "clip {}",
                 rules.species, rules.position.x, rules.position.y, rules.position.z, rules.yaw,
                 rules.clip);
}

void InterviewScene::turn() {
  // new_game.c: tickNewGameJijimon: on frame 0x23 the host faces the player and the questions
  // start (pstat 0xF3 = 0).
  const InterviewHost& rules = host_.rules;
  host_.yaw = assets::yawFromOriginal(rules.turnedYaw);
  static_cast<void>(host_.player->play(rules.turnedClip));
  core::logDebug("[port:story] tickNewGameJijimon (new_game.c:33): frame {}, rotation {}, clip {}; "
                 "the questions start",
                 rules.turnFrame, rules.turnedYaw, rules.turnedClip);
}

void InterviewScene::update(double frameSeconds, rhi::Extent extent) {
  // The host walks by its clip's root motion, turned the way it faces.
  const glm::vec3 step = host_.player->advance(static_cast<float>(frameSeconds));
  host_.position += glm::vec3{glm::rotate(glm::mat4{1.0F}, host_.yaw, glm::vec3{0.0F, 1.0F, 0.0F}) *
                              glm::vec4{step, 0.0F}};
  // new_game.c: loadNewGameScene: GsSetRefView2 from (0, 0, -0x1068) to the origin, the projection
  // 0x3E8 and the drawing offset's line as the projection's centre.
  const glm::vec3 eye = core::fromOriginalAxes(glm::vec3{0.0F, 0.0F, -camera_.distance});
  const glm::mat4 view = glm::lookAt(eye, glm::vec3{0.0F}, glm::vec3{0.0F, 1.0F, 0.0F});
  const float aspect = extent.height > 0
                           ? static_cast<float>(extent.width) / static_cast<float>(extent.height)
                           : 1.0F;
  const float fovY = 2.0F * std::atan(ScreenHalfLines / camera_.projection);
  // Vulkan's clip space has Y down: a centre below the middle moves the picture down.
  const float centre = (camera_.centreLine - ScreenHalfLines) / ScreenHalfLines;
  const glm::mat4 projection = glm::translate(glm::mat4{1.0F}, glm::vec3{0.0F, centre, 0.0F}) *
                               render::perspective(fovY, aspect, NearPlane, FarPlane);
  models_->setCamera({.view = view, .projection = projection, .viewport = {}});
  models_->clear();
  const glm::mat4 world = glm::rotate(glm::translate(glm::mat4{1.0F}, host_.position), host_.yaw,
                                      glm::vec3{0.0F, 1.0F, 0.0F});
  models_->submit({.model = host_.handle, .world = world, .joints = host_.player->jointMatrices()});
}

} // namespace dwe::app
