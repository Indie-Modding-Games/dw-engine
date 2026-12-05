#include <CommandList.hpp>
#include <CoreLog.hpp>
#include <FrameCapture.hpp>
#include <RenderCamera.hpp>
#include <Renderer.hpp>

#include <renderer/FrameRecorder.hpp>
#include <renderer/RendererParts.hpp>

#include <array>
#include <format>
#include <optional>
#include <utility>

namespace dwe::render {

namespace {

// Samples per pixel of the multisampled scene (Renderer::setMultisampling): 4 smooths edges well
// at a cost every GPU takes (Vulkan requires 4 for colour and depth targets).
constexpr std::uint32_t MsaaSamples = 4;

TargetFormats targetFormats(rhi::Device& device) {
  return {.color = rhi::swapchainFormat(device),
          .depth = rhi::bestDepthFormat(device),
          .samples = rhi::maxSampleCount(device, MsaaSamples)};
}

// Ends the frame, handing a requested capture of it to its callback once the GPU finished it.
void endFrame(RendererParts& parts, const rhi::Frame& frame) {
  std::optional<core::Result<rhi::FrameCapture>> capture;
  if (parts.captureDone) {
    capture = rhi::FrameCapture::record(parts.device, frame);
  }
  parts.upload.endFrame();
  parts.device.endFrame(frame);
  parts.recording = false;
  if (!capture) {
    return;
  }
  auto done = std::exchange(parts.captureDone, nullptr);
  if (*capture) {
    done((*capture)->read());
  } else {
    done(std::unexpected{capture->error()});
  }
}

} // namespace

core::Result<std::unique_ptr<Renderer>> Renderer::create(rhi::Device& device,
                                                         const RendererDesc& desc) {
  auto bindless = rhi::BindlessTable::create(device, desc.maxTextures);
  if (!bindless) {
    return std::unexpected{bindless.error()};
  }
  auto upload = rhi::UploadRing::create(device, desc.uploadBytesPerFrame);
  if (!upload) {
    return std::unexpected{upload.error()};
  }
  const TargetFormats formats = targetFormats(device);
  if (formats.color == rhi::Format::Undefined) {
    return core::fail("the swapchain's format is not one the renderer knows");
  }
  std::unique_ptr<Renderer> renderer{new Renderer{nullptr}};
  renderer->parts_ = std::make_unique<RendererParts>(*renderer, device, std::move(*bindless),
                                                     std::move(*upload), formats);

  constexpr std::array<std::byte, 4> White{std::byte{255}, std::byte{255}, std::byte{255},
                                           std::byte{255}};
  auto white = renderer->createTexture({.width = 1, .height = 1}, White);
  if (!white) {
    return std::unexpected{white.error()};
  }
  renderer->parts_->white = *white;
  core::logInfo("renderer: {} KiB of uploads per frame",
                renderer->parts_->upload.bytesPerFrame() / 1024);
  return renderer;
}

Renderer::Renderer(std::unique_ptr<RendererParts> parts) : parts_(std::move(parts)) {}

Renderer::~Renderer() = default;

bool Renderer::renderFrame(const FrameDesc& frame) {
  const auto begun = parts_->device.beginFrame();
  if (!begun) {
    return false;
  }
  RendererParts& parts = *parts_;
  parts.extent = {.width = begun->extent.width, .height = begun->extent.height};
  parts.upload.beginFrame(begun->slot);
  parts.sceneTextures.fit(parts.extent);

  rhi::CommandList commands{begun->commands, parts.textures.bindless()};
  FrameRecorder recorder{parts, commands, *begun, frame};
  recorder.prepare();
  parts.uploads.apply(commands, parts.textures, parts.upload);
  parts.recording = true;
  recorder.record();
  endFrame(parts, *begun);
  return true;
}

core::Result<rhi::GraphicsPipeline> Renderer::createPipeline(rhi::GraphicsPipelineDesc desc,
                                                             Pass pass) {
  desc.colorFormat = parts_->formats.color;
  desc.depthFormat = pass == Pass::Scene ? parts_->formats.depth : rhi::Format::Undefined;
  desc.multisampled = pass == Pass::Scene ? parts_->formats.samples : 1U;
  return rhi::GraphicsPipeline::create(parts_->device, parts_->textures.bindless(), desc);
}

void Renderer::setMultisampling(bool on) {
  parts_->multisampling = on && parts_->formats.samples > 1;
}

core::Result<TextureId> Renderer::createTexture(rhi::Extent extent,
                                                std::span<const std::byte> pixels, bool mipmapped) {
  auto image = pixels.empty()
                   ? rhi::Image::create(parts_->device, {.extent = extent,
                                                         .format = rhi::Format::Rgba8Unorm,
                                                         .usage = rhi::ImageUsage::Sampled,
                                                         .mipmapped = mipmapped})
                   : rhi::Image::createTexture(parts_->device, extent, pixels, mipmapped);
  if (!image) {
    return std::unexpected{image.error()};
  }
  return parts_->textures.add(std::move(*image));
}

core::Result<void> Renderer::updateTexture(TextureId texture, const rhi::Rect& region,
                                           std::span<const std::byte> pixels) {
  return parts_->textures.write(texture, region, pixels);
}

core::Result<TextureId> Renderer::queueTexture(rhi::Extent extent,
                                               std::span<const std::byte> pixels, bool mipmapped) {
  // Queued while recording, it would be sampled before its initialization
  // (apps/docs/modules/engine/render.md).
  if (parts_->recording) {
    return createTexture(extent, pixels, mipmapped);
  }
  const rhi::Rect whole = fullRect(extent);
  if (!pixels.empty()) {
    if (auto valid = rhi::checkImageWrite(extent, rhi::Format::Rgba8Unorm, whole, pixels.size());
        !valid) {
      return std::unexpected{valid.error()};
    }
    if (pixels.size() > parts_->upload.bytesPerFrame()) {
      return core::fail(
          std::format("a {}x{} texture does not fit in a frame's {} bytes of uploads; create it "
                      "at load time with createTexture",
                      extent.width, extent.height, parts_->upload.bytesPerFrame()));
    }
  }
  auto image = rhi::Image::create(parts_->device, {.extent = extent,
                                                   .format = rhi::Format::Rgba8Unorm,
                                                   .usage = rhi::ImageUsage::Sampled,
                                                   .initialize = false,
                                                   .mipmapped = mipmapped});
  if (!image) {
    return std::unexpected{image.error()};
  }
  auto texture = parts_->textures.add(std::move(*image));
  if (texture) {
    parts_->uploads.queue(*texture, whole, pixels, true);
  }
  return texture;
}

core::Result<void> Renderer::queueTextureUpdate(TextureId texture, const rhi::Rect& region,
                                                std::span<const std::byte> pixels) {
  const rhi::Image* image = parts_->textures.find(texture);
  if (image == nullptr) {
    return core::fail(std::format("there is no texture {}", texture.index));
  }
  if (auto valid = rhi::checkImageWrite(image->extent(), image->format(), region, pixels.size());
      !valid) {
    return valid;
  }
  if (pixels.size() > parts_->upload.bytesPerFrame()) {
    return core::fail(std::format("a {}x{} update does not fit in a frame's {} bytes of uploads",
                                  region.width, region.height, parts_->upload.bytesPerFrame()));
  }
  parts_->uploads.queue(texture, region, pixels, false);
  return {};
}

void Renderer::destroyTexture(TextureId texture) {
  if (parts_->textures.find(texture) == nullptr) {
    core::logWarning("cannot destroy texture {} (generation {}): there is no such texture",
                     texture.index, texture.generation);
    return;
  }
  parts_->uploads.forget(texture);
  parts_->sceneTextures.forget(texture);
  parts_->frameTargets.forget(texture);
  parts_->textures.remove(texture);
}

bool Renderer::textureWritePending(TextureId texture) const {
  return parts_->uploads.pending(texture);
}

std::optional<rhi::Extent> Renderer::textureExtent(TextureId texture) const {
  const rhi::Image* image = parts_->textures.find(texture);
  if (image == nullptr) {
    return std::nullopt;
  }
  return image->extent();
}

TextureId Renderer::whiteTexture() const {
  return parts_->white;
}

SceneTextures& Renderer::sceneTextures() {
  return parts_->sceneTextures;
}

rhi::Device& Renderer::device() const {
  return parts_->device;
}

const rhi::BindlessTable& Renderer::bindless() const {
  return parts_->textures.bindless();
}

rhi::Extent Renderer::targetExtent() const {
  return parts_->extent;
}

void Renderer::captureNextFrame(std::function<void(core::Result<rhi::CapturedImage>)> done) {
  parts_->captureDone = std::move(done);
}

} // namespace dwe::render
