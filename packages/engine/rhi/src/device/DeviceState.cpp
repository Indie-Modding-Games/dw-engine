#include "device/DeviceState.hpp"

#include <RhiGpuReport.hpp>

#include <vk_mem_alloc.h>

namespace dwe::rhi {

DeviceState::~DeviceState() {
  if (gpu.device.device != VK_NULL_HANDLE) {
    if (!gpuDeviceLost()) {
      vkDeviceWaitIdle(gpu.device);
    }
    retired.destroyUpTo(frames.submittedFrames() + 1);
    pipelineCache.save();
    pipelineCache.destroy();
    gpuForgetDevice(gpu.device);
    vmaDestroyAllocator(gpu.allocator);
    frames.destroy();
    swapchain.destroy();
    vkb::destroy_device(gpu.device);
  }
  if (gpu.surface != VK_NULL_HANDLE) {
    vkb::destroy_surface(gpu.instance, gpu.surface);
  }
  if (gpu.instance.instance != VK_NULL_HANDLE) {
    vkb::destroy_instance(gpu.instance);
  }
}

} // namespace dwe::rhi
