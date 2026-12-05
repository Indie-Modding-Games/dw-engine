#pragma once

#include <vulkan/vulkan.h>

#include <optional>

namespace dwe::rhi {

// The entry points the renderer takes from synchronization2 and dynamic rendering, owned by the
// device that loaded them. On the 1.3 and 1.4 paths they are the loader's core ones; on the 1.2
// compatible path the device has them only under their extension names, which a strict driver
// returns from vkGetDeviceProcAddr alone.
struct Sync2Calls {
  PFN_vkCmdBeginRendering beginRendering = vkCmdBeginRendering;
  PFN_vkCmdEndRendering endRendering = vkCmdEndRendering;
  PFN_vkCmdPipelineBarrier2 pipelineBarrier2 = vkCmdPipelineBarrier2;
  PFN_vkQueueSubmit2 queueSubmit2 = vkQueueSubmit2;
};

// `device`'s extension entry points; nothing when one is missing.
std::optional<Sync2Calls> loadExtensionSync2(VkDevice device);

} // namespace dwe::rhi
