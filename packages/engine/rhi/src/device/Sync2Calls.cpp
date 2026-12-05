#include "device/Sync2Calls.hpp"

namespace dwe::rhi {
namespace {

template <typename Function>
Function load(VkDevice device, const char* name) {
  return reinterpret_cast<Function>(vkGetDeviceProcAddr(device, name));
}

} // namespace

std::optional<Sync2Calls> loadExtensionSync2(VkDevice device) {
  const Sync2Calls loaded{
      .beginRendering = load<PFN_vkCmdBeginRendering>(device, "vkCmdBeginRenderingKHR"),
      .endRendering = load<PFN_vkCmdEndRendering>(device, "vkCmdEndRenderingKHR"),
      .pipelineBarrier2 = load<PFN_vkCmdPipelineBarrier2>(device, "vkCmdPipelineBarrier2KHR"),
      .queueSubmit2 = load<PFN_vkQueueSubmit2>(device, "vkQueueSubmit2KHR")};
  if (loaded.beginRendering == nullptr || loaded.endRendering == nullptr ||
      loaded.pipelineBarrier2 == nullptr || loaded.queueSubmit2 == nullptr) {
    return std::nullopt;
  }
  return loaded;
}

} // namespace dwe::rhi
