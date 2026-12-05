#pragma once

#include <CommandList.hpp>
#include <RenderDrawer.hpp>
#include <Renderer.hpp>
#include <RhiDevice.hpp>
#include <RhiTypes.hpp>

#include <renderer/RendererParts.hpp>

namespace dwe::render {

// One frame's passes recorded into a begun frame: the texture scenes, the scene with depth, the
// post pass when the frame has one, the UI and the debug overlay.
class FrameRecorder {
public:
  FrameRecorder(RendererParts& parts, rhi::CommandList& commands, const rhi::Frame& begun,
                const FrameDesc& frame);

  // Lets every drawer upload what it draws, before the frame's texture copies.
  void prepare();
  void record();

private:
  // Whether the scene draws multisampled, turning multisampling off when its targets cannot be
  // made.
  bool multisampled();
  // The scene pass; returns the texture it drew into when the frame has a post pass.
  const rhi::Image* drawScene();
  void drawSceneDrawers(bool scaled);
  void drawPost(const rhi::Image& sceneColor);
  void drawUi();

  RendererParts* parts_;
  rhi::CommandList* commands_;
  const rhi::Frame* begun_;
  const FrameDesc* frame_;
  // The window's size, the region the game draws in, and the size the scene draws at.
  rhi::Extent extent_;
  rhi::Extent gameExtent_;
  rhi::Extent sceneExtent_;
  rhi::Extent drawnExtent_;
  Drawer* post_;
};

} // namespace dwe::render
