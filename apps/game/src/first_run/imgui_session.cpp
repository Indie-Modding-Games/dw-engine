#include "imgui_session.hpp"

#include <dwe/content/team_packs.hpp>
#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>

#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_vulkan.h>

#include <algorithm>
#include <cstring>
#include <span>
#include <string>

#include "first_run_constants.hpp"
#include "first_run_messages.hpp"

namespace dwe::app::first_run {
namespace {

void checkVulkan(VkResult result) {
  if (result != VK_SUCCESS) {
    core::logError("{}", core::formatMessage(messages::VulkanError, static_cast<int>(result)));
  }
}

// ImGui keeps the font's bytes and frees them with the atlas.
void addFont(ImGuiIO& io, std::span<const std::byte> font, const ImFontConfig* config) {
  void* bytes = IM_ALLOC(font.size());
  std::memcpy(bytes, font.data(), font.size());
  io.Fonts->AddFontFromMemoryTTF(bytes, static_cast<int>(font.size()), TextSize, config);
}

void addCjkFonts(ImGuiIO& io, std::string_view language) {
  std::array order = CjkFonts;
  std::ranges::stable_partition(
      order, [&](const CjkFont& font) { return language.starts_with(font.language); });
  ImFontConfig merge;
  merge.MergeMode = true;
  for (const CjkFont& cjk : order) {
    const auto font = content::readTeamPackFile(content::teamPacksFolder(), GamePack, cjk.file);
    if (!font) {
      core::logWarning("{}",
                       core::formatMessage(messages::NoCjkFont, cjk.file, font.error().message));
      continue;
    }
    addFont(io, *font, &merge);
  }
}

void addFonts(ImGuiIO& io, std::string_view language) {
  const auto font = content::readTeamPackFile(content::teamPacksFolder(), GamePack, FontFile);
  if (!font) {
    core::logWarning("{}", core::formatMessage(messages::NoFont, font.error().message));
    return;
  }
  addFont(io, *font, nullptr);
  addCjkFonts(io, language);
}

ImGui_ImplVulkan_InitInfo vulkanInfo(const rhi::NativeHandles& handles) {
  ImGui_ImplVulkan_InitInfo info{};
  info.ApiVersion = handles.apiVersion;
  info.Instance = handles.instance;
  info.PhysicalDevice = handles.physicalDevice;
  info.Device = handles.device;
  info.QueueFamily = handles.queueFamily;
  info.Queue = handles.queue;
  info.DescriptorPoolSize = TextureDescriptors;
  info.MinImageCount = MinimumSwapchainImages;
  info.ImageCount = std::max(handles.imageCount, info.MinImageCount);
  info.UseDynamicRendering = true;
  info.PipelineInfoMain.PipelineRenderingCreateInfo.sType =
      VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO_KHR;
  info.PipelineInfoMain.PipelineRenderingCreateInfo.colorAttachmentCount = 1;
  info.PipelineInfoMain.PipelineRenderingCreateInfo.pColorAttachmentFormats =
      &handles.swapchainFormat;
  info.CheckVkResultFn = checkVulkan;
  return info;
}

} // namespace

core::Result<std::unique_ptr<ImGuiSession>>
ImGuiSession::create(platform::Window& window, rhi::Device& device, std::string_view language) {
  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
  io.IniFilename = nullptr;
  ImGui::StyleColorsDark();
  addFonts(io, language);
  if (!ImGui_ImplSDL3_InitForVulkan(window.sdlWindow())) {
    ImGui::DestroyContext();
    return core::fail(std::string{messages::NoSdlBackend});
  }
  const rhi::NativeHandles handles = device.nativeHandles();
  ImGui_ImplVulkan_InitInfo info = vulkanInfo(handles);
  if (!ImGui_ImplVulkan_Init(&info)) {
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    return core::fail(std::string{messages::NoVulkanBackend});
  }
  return std::unique_ptr<ImGuiSession>{new ImGuiSession{device}};
}

ImGuiSession::~ImGuiSession() {
  device_->waitIdle();
  ImGui_ImplVulkan_Shutdown();
  ImGui_ImplSDL3_Shutdown();
  ImGui::DestroyContext();
}

} // namespace dwe::app::first_run
