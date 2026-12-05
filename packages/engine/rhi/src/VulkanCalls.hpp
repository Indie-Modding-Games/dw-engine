#pragma once

#include <CoreError.hpp>
#include <RhiDevice.hpp>
#include <RhiTypes.hpp>
#include <SystemCheck.hpp>

#include <vulkan/vulkan.h>

#include <cstdint>
#include <functional>
#include <span>
#include <string_view>

namespace dwe::rhi {

struct Sync2Calls;

// A GPU's name, vendor, kind, API version and driver.
GpuInfo describeGpu(VkPhysicalDevice device);

std::string_view gpuKindName(GpuKind kind);

// The Vulkan format of a Format.
VkFormat toVulkan(Format format);

// The Format of a Vulkan format, Undefined for the ones this module does not name.
Format fromVulkan(VkFormat format);

// The aspect (color or depth) of the images of a format.
VkImageAspectFlags aspectOf(Format format);

// The recording helpers take the device's Sync2Calls (DeviceState::gpu).

// Records a barrier that moves a whole image (every mip level), of the given aspect, from one
// layout to another.
void transitionImage(const Sync2Calls& calls, VkCommandBuffer commands, VkImage image,
                     VkImageAspectFlags aspect, VkImageLayout from, VkImageLayout to,
                     VkPipelineStageFlags2 srcStage, VkAccessFlags2 srcAccess,
                     VkPipelineStageFlags2 dstStage, VkAccessFlags2 dstAccess);

// Records a clear of a whole sampled color image to transparent black, moving it from the undefined
// layout (its contents discarded) to the shader read layout.
void recordImageClear(const Sync2Calls& calls, VkCommandBuffer commands, VkImage image);

// Records a copy of tightly packed texels from source, at offset, into region of a sampled color
// image in the shader read layout, which it waits for earlier reads of and returns to.
// With more than one mip level (an image of `extent`), the levels after the first are blitted again
// from it.
void recordImageWrite(const Sync2Calls& calls, VkCommandBuffer commands, VkImage image,
                      VkBuffer source, VkDeviceSize offset, const Rect& region, Extent extent = {},
                      std::uint32_t mipLevels = 1);

// Moves a fresh color image to the shader read layout and fills it from the CPU (Vulkan 1.4 host
// image copy), with no command buffer or staging buffer. The GPU must not be using the image.
core::Result<void> hostWriteImage(VkDevice device, const HostImageCopy& host, VkImage image,
                                  std::uint32_t mipLevels,
                                  std::span<const VkMemoryToImageCopy> regions);

// Records commands with record, submits them and waits for the GPU to finish them. For uploads
// outside the frame: they come after every frame submitted so far in submission order, and before
// every later one.
core::Result<void> submitAndWait(Device& device,
                                 const std::function<void(VkCommandBuffer)>& record);

} // namespace dwe::rhi
