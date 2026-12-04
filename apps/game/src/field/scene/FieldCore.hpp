#pragma once

#include <dwe/assets/map_table.hpp>
#include <dwe/game/field/field.hpp>
#include <dwe/render/map_renderer.hpp>
#include <dwe/render/map_scene.hpp>
#include <dwe/render/model_renderer.hpp>
#include <dwe/scene/world.hpp>

#include <memory>
#include <optional>

#include "core/display/GraphicsOptions.hpp"
#include "field/scene/FieldFrame.hpp"
#include "field/scene/FieldStage.hpp"
#include "field/scene/MapShown.hpp"

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::render {
class Renderer;
} // namespace dwe::render

namespace dwe::app {

// What every part of the field shares: the renderers, the world and the field that moves it, the
// map shown and the frame being drawn.
struct FieldCore {
  explicit FieldCore(const assets::VirtualFileSystem& vfs) : files(&vfs) {}

  const assets::VirtualFileSystem* files;
  render::Renderer* renderer = nullptr;
  std::unique_ptr<render::MapRenderer> mapRenderer;
  std::unique_ptr<render::ModelRenderer> models;
  std::unique_ptr<ScenePrimDrawer> primDrawer;
  scene::World world;
  std::unique_ptr<game::field::Field> field;
  std::optional<assets::MapTable> mapTable;
  render::MapSceneData map;
  FieldStage stage;
  GraphicsOptions graphics;
  FieldFrame frame;
  MapShown shown;
};

} // namespace dwe::app
