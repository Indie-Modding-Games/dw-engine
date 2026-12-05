#pragma once

#include <RhiImage.hpp>
#include <RhiTypes.hpp>
#include <UploadRing.hpp>

#include <vulkan/vulkan.h>

namespace dwe::rhi {

struct Sync2Calls;

// Records the barriers, layout changes, clears and copies of render targets and sampled images into
// a command buffer, which must be recording. CommandList adds the passes and the draws.
class ImageCommands {
public:
  ImageCommands(VkCommandBuffer commands, const Sync2Calls& calls)
      : commands_(commands), calls_(&calls) {}

  // Makes what earlier passes drew into color targets visible to later passes that load them, and
  // keeps those passes from drawing before the earlier ones finish.
  void colorPassBarrier();

  // Moves a depth target to the attachment layout, discarding what it held, once earlier frames
  // finish with it. For depth targets cleared every frame.
  void prepareDepthTarget(const Image& depth);
  // The same for a color target that is not sampled (a multisampled one, cleared every frame).
  void prepareColorTarget(const Image& color);

  // A sampled color target, cleared or drawn over (its pixels kept) in each use. Call outside
  // rendering; finish before sampling.
  void prepareSampledTarget(const Image& color);
  void finishSampledTarget(const Image& color);

  // Records a clear of a sampled image created with ImageDesc::initialize off, which it must be
  // before anything samples it. Outside rendering only.
  void initializeImage(const Image& image);

  // Records a copy of region.width * region.height tightly packed texels, written to source this
  // frame, into a region of a sampled color image. Draws recorded later see the new texels. Outside
  // rendering only.
  void writeImage(const Image& image, const Rect& region, const UploadAllocation& source);

  // The raw command buffer, for third-party renderers (the debug UI).
  [[nodiscard]] VkCommandBuffer native() const { return commands_; }

protected:
  [[nodiscard]] const Sync2Calls& calls() const { return *calls_; }

private:
  VkCommandBuffer commands_;
  const Sync2Calls* calls_;
};

} // namespace dwe::rhi
