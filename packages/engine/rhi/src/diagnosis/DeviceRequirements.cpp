#include <RhiGpuDiagnosis.hpp>

#include <string>
#include <string_view>
#include <vector>

#include "diagnosis/DiagnosisText.hpp"

namespace dwe::rhi {
namespace {

using diagnosis::atLeast;

std::vector<std::string> missingCommon(const DeviceCaps& caps) {
  std::vector<std::string> missing;
  const auto need = [&missing](bool has, std::string_view name) {
    if (!has) {
      missing.emplace_back(name);
    }
  };
  need(caps.graphicsQueue, "graphicsQueue");
  need(caps.swapchain, "VK_KHR_swapchain");
  need(caps.samplerAnisotropy, "samplerAnisotropy");
  need(caps.descriptorIndexing, "descriptorIndexing");
  need(caps.runtimeDescriptorArray, "runtimeDescriptorArray");
  need(caps.descriptorBindingPartiallyBound, "descriptorBindingPartiallyBound");
  need(caps.descriptorBindingSampledImageUpdateAfterBind,
       "descriptorBindingSampledImageUpdateAfterBind");
  need(caps.descriptorBindingUpdateUnusedWhilePending, "descriptorBindingUpdateUnusedWhilePending");
  need(caps.shaderSampledImageArrayNonUniformIndexing, "shaderSampledImageArrayNonUniformIndexing");
  need(caps.bufferDeviceAddress, "bufferDeviceAddress");
  need(caps.separateDepthStencilLayouts, "separateDepthStencilLayouts");
  return missing;
}

} // namespace

std::vector<std::string> missingForCore13(const DeviceFacts& device) {
  if (!atLeast(device.gpu.apiVersion, 1, 3)) {
    return {"Vulkan 1.3"};
  }
  std::vector<std::string> missing = missingCommon(device.caps);
  if (!device.caps.dynamicRendering) {
    missing.emplace_back("dynamicRendering");
  }
  if (!device.caps.synchronization2) {
    missing.emplace_back("synchronization2");
  }
  return missing;
}

std::vector<std::string> missingForCompatible12(const DeviceFacts& device) {
  if (!atLeast(device.gpu.apiVersion, 1, 2)) {
    return {"Vulkan 1.2"};
  }
  std::vector<std::string> missing = missingCommon(device.caps);
  if (!device.caps.dynamicRenderingExtension) {
    missing.emplace_back("VK_KHR_dynamic_rendering");
  }
  if (!device.caps.synchronization2Extension) {
    missing.emplace_back("VK_KHR_synchronization2");
  }
  return missing;
}

} // namespace dwe::rhi
