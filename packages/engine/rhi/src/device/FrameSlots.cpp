#include "device/FrameSlots.hpp"

#include <RhiGpuReport.hpp>

#include <cstdint>

namespace dwe::rhi {
namespace {

core::Result<void> createSlot(VkDevice device, std::uint32_t queueFamily, FrameSlot& slot) {
  VkCommandPoolCreateInfo poolInfo{};
  poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
  poolInfo.queueFamilyIndex = queueFamily;
  if (vkCreateCommandPool(device, &poolInfo, nullptr, &slot.pool) != VK_SUCCESS) {
    return core::fail("could not create a command pool");
  }

  VkCommandBufferAllocateInfo allocateInfo{};
  allocateInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
  allocateInfo.commandPool = slot.pool;
  allocateInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
  allocateInfo.commandBufferCount = 1;
  vkAllocateCommandBuffers(device, &allocateInfo, &slot.commands);

  VkSemaphoreCreateInfo semaphoreInfo{
      .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, .pNext = nullptr, .flags = 0};
  if (gpuCheck("vkCreateSemaphore (image acquired)",
               vkCreateSemaphore(device, &semaphoreInfo, nullptr, &slot.imageAcquired)) !=
      VK_SUCCESS) {
    return core::fail("could not create the acquire semaphore of a frame");
  }

  VkFenceCreateInfo fenceInfo{.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
                              .pNext = nullptr,
                              .flags = VK_FENCE_CREATE_SIGNALED_BIT};
  if (gpuCheck("vkCreateFence (frame finished)",
               vkCreateFence(device, &fenceInfo, nullptr, &slot.finished)) != VK_SUCCESS) {
    return core::fail("could not create the finished fence of a frame");
  }
  return {};
}

} // namespace

core::Result<void> FrameSlots::create(VkDevice device, std::uint32_t queueFamily) {
  device_ = device;
  for (FrameSlot& slot : slots_) {
    if (auto created = createSlot(device, queueFamily, slot); !created) {
      return created;
    }
  }
  return {};
}

void FrameSlots::destroy() {
  if (device_ == VK_NULL_HANDLE) {
    return;
  }
  for (FrameSlot& slot : slots_) {
    vkDestroyFence(device_, slot.finished, nullptr);
    vkDestroySemaphore(device_, slot.imageAcquired, nullptr);
    vkDestroyCommandPool(device_, slot.pool, nullptr);
  }
}

bool FrameSlots::waitForCurrent() {
  return gpuCheck("vkWaitForFences (previous frame)",
                  vkWaitForFences(device_, 1, &slots_.at(index_).finished, VK_TRUE, UINT64_MAX)) ==
         VK_SUCCESS;
}

VkCommandBuffer FrameSlots::beginRecording() {
  FrameSlot& slot = slots_.at(index_);
  vkResetFences(device_, 1, &slot.finished);
  vkResetCommandPool(device_, slot.pool, 0);

  VkCommandBufferBeginInfo beginInfo{};
  beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
  beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  gpuCheck("vkBeginCommandBuffer", vkBeginCommandBuffer(slot.commands, &beginInfo));
  return slot.commands;
}

void FrameSlots::submit(const Sync2Calls& calls, VkQueue queue, const Frame& frame,
                        VkSemaphore renderFinished) {
  FrameSlot& slot = slots_.at(index_);
  VkSemaphoreSubmitInfo wait{};
  wait.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
  wait.semaphore = slot.imageAcquired;
  wait.stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;

  VkSemaphoreSubmitInfo signal{};
  signal.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO;
  signal.semaphore = renderFinished;
  signal.stageMask = VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT;

  VkCommandBufferSubmitInfo commands{};
  commands.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
  commands.commandBuffer = frame.commands;

  VkSubmitInfo2 submitInfo{};
  submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
  submitInfo.waitSemaphoreInfoCount = 1;
  submitInfo.pWaitSemaphoreInfos = &wait;
  submitInfo.commandBufferInfoCount = 1;
  submitInfo.pCommandBufferInfos = &commands;
  submitInfo.signalSemaphoreInfoCount = 1;
  submitInfo.pSignalSemaphoreInfos = &signal;
  gpuCheck("vkQueueSubmit2 (frame)", calls.queueSubmit2(queue, 1, &submitInfo, slot.finished));
  slot.submittedFrame = ++submitted_;
}

} // namespace dwe::rhi
