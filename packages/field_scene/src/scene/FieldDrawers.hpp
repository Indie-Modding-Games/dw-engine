#pragma once

#include <RenderDrawer.hpp>
#include <Renderer.hpp>

#include <array>
#include <optional>
#include <span>

namespace dwe::app {

struct FieldCore;

// Gives the model renderer the map camera once the background drawer has sized it to the frame.
class CameraSync final : public render::Drawer {
public:
  explicit CameraSync(FieldCore& core) : core_(core) {}
  void prepare(render::PrepareContext& context) override;
  void draw(render::DrawContext& /*context*/) override {}

private:
  FieldCore& core_;
};

// The field's drawers in the order the app draws them: background, ground, models (opaque), map
// depth layers, models (translucent), the weather, the mist with whoever shows through it and the
// scene's primitives.
class FieldDrawers {
public:
  explicit FieldDrawers(FieldCore& core) : core_(core), cameraSync_(core) {}
  // Puts the renderers' drawers in order, the weather's between the models and the primitives.
  void attach(render::Drawer& weather);
  // The scene drawers for FrameDesc::scene, in order.
  [[nodiscard]] std::span<render::Drawer* const> drawers();
  // HD scenery's background pass for FrameDesc::textureScenes, while drawers() draw the map
  // (nothing while a scene hides the scenery or the map layer is off).
  [[nodiscard]] std::optional<render::TextureScene> hdSceneryScene() const;

private:
  [[nodiscard]] bool sceneryOff() const;

  FieldCore& core_;
  CameraSync cameraSync_;
  std::array<render::Drawer*, 11> drawers_{};
  // The drawers while a scene hides the scenery: the models and the scene's primitives only.
  std::array<render::Drawer*, 4> stageDrawers_{};
};

} // namespace dwe::app
