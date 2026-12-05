#pragma once

#include <CoreError.hpp>
#include <RhiDevice.hpp>

#include <vulkan/vulkan.h>

#include <array>
#include <cstddef>
#include <cstdint>

#include "device/Sync2Calls.hpp"

namespace dwe::rhi {

// The command buffer, semaphore and fence of one of the FramesInFlight slots.
struct FrameSlot {
  VkCommandPool pool = VK_NULL_HANDLE;
  VkCommandBuffer commands = VK_NULL_HANDLE;
  VkSemaphore imageAcquired = VK_NULL_HANDLE;
  VkFence finished = VK_NULL_HANDLE;
  // The number of the frame last submitted from this slot, which its fence waits for.
  std::uint64_t submittedFrame = 0;
};

// The frames in flight: the slot the next frame records into, and how many frames were submitted.
class FrameSlots {
public:
  core::Result<void> create(VkDevice device, std::uint32_t queueFamily);
  void destroy();

  // Waits until the GPU has finished the current slot's last frame; false when the wait failed.
  bool waitForCurrent();
  [[nodiscard]] const FrameSlot& current() const { return slots_.at(index_); }
  [[nodiscard]] std::uint32_t currentIndex() const { return static_cast<std::uint32_t>(index_); }
  // Resets the current slot and starts recording its commands.
  VkCommandBuffer beginRecording();
  // Submits the frame recorded in the current slot: it waits for its image to be acquired and
  // signals `renderFinished`.
  void submit(const Sync2Calls& calls, VkQueue queue, const Frame& frame,
              VkSemaphore renderFinished);
  void advance() { index_ = (index_ + 1) % FramesInFlight; }
  [[nodiscard]] std::uint64_t submittedFrames() const { return submitted_; }

private:
  VkDevice device_ = VK_NULL_HANDLE;
  std::array<FrameSlot, FramesInFlight> slots_{};
  std::size_t index_ = 0;
  std::uint64_t submitted_ = 0;
};

} // namespace dwe::rhi
