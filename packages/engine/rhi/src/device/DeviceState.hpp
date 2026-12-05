#pragma once

#include <PlatformWindow.hpp>

#include "device/FrameSlots.hpp"
#include "device/GpuContext.hpp"
#include "device/HostImageCopies.hpp"
#include "device/PipelineCache.hpp"
#include "device/RetireQueue.hpp"
#include "device/WindowSwapchain.hpp"

namespace dwe::rhi {

// Everything a Device owns, torn down in the order the GPU needs: the work in flight first, the
// instance last.
struct DeviceState {
  DeviceState(const platform::Window& window, bool vsync) : swapchain{window, gpu, vsync} {}
  DeviceState(const DeviceState&) = delete;
  DeviceState& operator=(const DeviceState&) = delete;
  DeviceState(DeviceState&&) = delete;
  DeviceState& operator=(DeviceState&&) = delete;
  ~DeviceState();

  GpuContext gpu;
  HostImageCopies hostCopies;
  PipelineCache pipelineCache;
  RetireQueue retired;
  FrameSlots frames;
  WindowSwapchain swapchain;
};

} // namespace dwe::rhi
