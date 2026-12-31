#pragma once

#include <Field.hpp>
#include <FieldStage.hpp>
#include <GraphicsOptions.hpp>
#include <MapRenderer.hpp>
#include <MapShown.hpp>
#include <MapTable.hpp>
#include <RenderMapScene.hpp>
#include <SceneWorld.hpp>

#include <memory>
#include <optional>

#include "map/MapReadAhead.hpp"
#include "scene/FieldFrame.hpp"

namespace dwe::assets {
class PakFileSystem;
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::render {
class ModelRenderer;
class Renderer;
} // namespace dwe::render

namespace dwe::app {

// What every part of the field shares: the renderers, the world and the field that moves it, the
// map shown and the frame being drawn.
struct FieldCore {
  explicit FieldCore(const assets::VirtualFileSystem& vfs) : files(&vfs) {}

  const assets::VirtualFileSystem* files;
  // The base pack's species as smooth motion draws them (dw-extractor: polish/PolishPack.hpp).
  std::shared_ptr<const assets::PakFileSystem> drawnClips;
  render::Renderer* renderer = nullptr;
  std::unique_ptr<render::MapRenderer> mapRenderer;
  std::unique_ptr<render::ModelRenderer> models;
  std::unique_ptr<ScenePrimDrawer> primDrawer;
  // A finished map's mist, under the rest of the primitives.
  std::unique_ptr<ScenePrimDrawer> mistDrawer;
  scene::World world;
  std::unique_ptr<game::field::Field> field;
  std::optional<assets::MapTable> mapTable;
  render::MapSceneData map;
  FieldStage stage;
  GraphicsOptions graphics;
  FieldFrame frame;
  MapShown shown;
  MapReadAhead readAhead;
};

} // namespace dwe::app
