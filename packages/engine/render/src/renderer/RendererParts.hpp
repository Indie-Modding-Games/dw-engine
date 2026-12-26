#pragma once

#include <CoreError.hpp>
#include <FrameCapture.hpp>
#include <RhiBindless.hpp>
#include <RhiDevice.hpp>
#include <SceneTextures.hpp>
#include <UploadRing.hpp>

#include <renderer/FrameTargets.hpp>
#include <renderer/StretchPass.hpp>
#include <renderer/TextureStore.hpp>
#include <renderer/TextureUploads.hpp>

#include <functional>
#include <memory>
#include <utility>

namespace dwe::render {

class ModelPipelines;
class Renderer;

// The pieces of a Renderer: its textures and their uploads, the targets of its passes and the
// state of the frame being drawn.
struct RendererParts {
  RendererParts(Renderer& renderer, rhi::Device& device,
                std::unique_ptr<rhi::BindlessTable> bindless, rhi::UploadRing upload,
                const TargetFormats& formats)
      : device(device), formats(formats), textures(std::move(bindless)), upload(std::move(upload)),
        frameTargets(device, textures, uploads, formats), sceneTextures(device, textures, formats),
        stretch(renderer) {}

  rhi::Device& device;
  TargetFormats formats;
  TextureStore textures;
  rhi::UploadRing upload;
  TextureUploads uploads;
  FrameTargets frameTargets;
  SceneTextures sceneTextures;
  StretchPass stretch;
  // Owned by the model renderers alive.
  std::weak_ptr<const ModelPipelines> modelPipelines;
  bool multisampling = false;
  rhi::TextureId white;
  // The size of the targets of the last frame drawn.
  rhi::Extent extent;
  // Set once a frame has recorded its pending writes: queueTexture then makes textures at once.
  bool recording = false;
  std::function<void(core::Result<rhi::CapturedImage>)> captureDone;
};

} // namespace dwe::render
