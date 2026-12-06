#include <DebugImGuiVulkan.hpp>

#include <algorithm>

namespace dwe::debug {

ImGui_ImplVulkan_InitInfo imguiVulkanInfo(const rhi::NativeHandles& handles,
                                          std::uint32_t descriptors, std::uint32_t minImageCount,
                                          void (*check)(VkResult)) {
  ImGui_ImplVulkan_InitInfo info{};
  info.ApiVersion = handles.apiVersion;
  info.Instance = handles.instance;
  info.PhysicalDevice = handles.physicalDevice;
  info.Device = handles.device;
  info.QueueFamily = handles.queueFamily;
  info.Queue = handles.queue;
  info.DescriptorPoolSize = descriptors;
  info.MinImageCount = minImageCount;
  info.ImageCount = std::max(handles.imageCount, info.MinImageCount);
  info.UseDynamicRendering = true;
  info.PipelineInfoMain.PipelineRenderingCreateInfo.sType =
      VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO_KHR;
  info.PipelineInfoMain.PipelineRenderingCreateInfo.colorAttachmentCount = 1;
  info.PipelineInfoMain.PipelineRenderingCreateInfo.pColorAttachmentFormats =
      &handles.swapchainFormat;
  info.CheckVkResultFn = check;
  return info;
}

} // namespace dwe::debug
