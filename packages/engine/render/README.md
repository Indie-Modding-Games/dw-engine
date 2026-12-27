# render

The game's rendering on top of `rhi`: the renderer and its passes, the field maps, the models, the
UI's quads and the scene's light and colour. Depends on `assets`, `core` and `rhi` (`systems` layer).
Read [modules/engine/render](https://docs.project-folder.com/modules/engine/render).

## Public files

- `Renderer.hpp`: the render foundation; textures, pipelines and each frame's passes
- `RenderDrawer.hpp`: the drawer interface and the contexts of its prepare and draw
- `PackedTexture.hpp`: a texture from levels packed ahead of time
- `SceneTextures.hpp`: textures scenes are drawn into before the window's passes
- `RenderCamera.hpp`: a perspective camera and full-target viewports
- `RenderScreenTarget.hpp`: the size a screen-shaped target or a scaled scene is drawn at
- `RenderUploadBudget.hpp`: how much of a frame's upload memory texture copies may take
- `RenderFrameCompare.hpp`: compares two captured frames by layout and detail
- `MapRenderer.hpp`: a field map's renderer; its pieces and drawers
- `MapCamera.hpp`: a map's camera for a viewport of any size
- `MapViewpoint.hpp`: a map camera's fixed viewpoint and its projection onto the background
- `MapView.hpp`: the camera a map is drawn with: following, shake and stage cameras
- `MapColors.hpp`: a map's palettes, their time-of-day fade, shade and grade
- `MapPaletteFade.hpp`: which palette rows a background fades between and how far
- `MapBillboards.hpp`: billboard textures, markers and the sprites drawn upright on the field
- `MapHdScenery.hpp`: the high-definition scenery switch and its quality
- `MapCutouts.hpp`: which depth-layer sprites are cut-outs of the background
- `RenderMapLayers.hpp`: a map's depth-layer sprites in the original's ordering table
- `MapLayerInstances.hpp`: where each depth-layer instance is and whether it is drawn
- `MapLayerPart.hpp`: `MapLayerPart`, a part of a map's sprite that the story broke up
- `MapDayLight.hpp`: the light of a renewed map through the day
- `MapFacings.hpp`: the pieces that turn to face a place
- `MapGroundLight.hpp`: the light of the ground a character stands on
- `MapLayeredTextures.hpp`: the pictures of a map in layers on the GPU
- `MapLayersLook.hpp`: what the player lets a map in layers do
- `MapLiving.hpp`: what the game and a map in layers tell each other
- `MapStander.hpp`: the characters a map in layers must not hide
- `MapSwitches.hpp`: whether a trigger of the story is set
- `MapWaterShore.hpp`: the shore of a map's water, ready for its shader
- `WaveArrivals.hpp`: the waves that reach the shore, to be heard
- `RenderMapScene.hpp`: what a map scene draws and its time-of-day rules
- `RenderSceneLight.hpp`: the lights painted in a map's background
- `RenderGroundShadows.hpp`: the characters' round shadows on the field
- `RenderHdSceneryWrap.hpp`: the strips of a wrapped HD target a scroll uncovers
- `RenderSceneryUpscale.hpp`: the edge-directed upscaler of backgrounds and textures
- `UpscaleCache.hpp`: the on-disk cache of upscaled images
- `TextureUpscaleJob.hpp`: a model texture's upscale, in the background or at once
- `ModelRenderer.hpp`: the models, their textures, lighting and draws
- `SceneGrade.hpp`: the scene's light and colour pass
- `QuadBatch.hpp`: textured, tinted rectangles for the UI
- `ScreenFade.hpp`: the original's fades to black and to white
- `SlotMap.hpp`: values reached by generational keys

## Diagram

```mermaid
graph LR
  Game -->|FrameDesc| Renderer
  Renderer --> FrameRecorder[renderer/FrameRecorder]
  FrameRecorder -->|prepare, draw| Drawer
  MapRenderer -.drawers.-> Drawer
  ModelRenderer -.drawers.-> Drawer
  QuadBatch -.-> Drawer
  SceneGrade -.post.-> Drawer
  MapRenderer --> MapView & MapColors & MapBillboards & MapHdScenery & RenderMapLayers
  Renderer --> SceneTextures
```

## Build

```sh
packages/tooling/dev.sh build --filter render
packages/tooling/dev.sh test --filter render       # its tests (ctest label render)
packages/tooling/dev.sh test --filter ...render    # and those of everything that depends on it
```
