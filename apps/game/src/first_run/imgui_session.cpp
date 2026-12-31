#include "imgui_session.hpp"

#include <ContentTeamPacks.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <DebugImGuiVulkan.hpp>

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
  ImGui_ImplVulkan_InitInfo info =
      debug::imguiVulkanInfo(handles, TextureDescriptors, MinimumSwapchainImages, checkVulkan);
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

void beginFrame() {
  ImGui_ImplVulkan_NewFrame();
  ImGui_ImplSDL3_NewFrame();
  ImGui::NewFrame();
}

void present(platform::Platform& platform, rhi::Device& device) {
  ImGui::Render();
  const auto frame = device.beginFrame();
  if (!frame) {
    platform.waitForEvents(NoFrameWait);
    return;
  }
  device.beginRendering(*frame, BackgroundColor);
  ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), frame->commands);
  device.endRendering(*frame);
  device.endFrame(*frame);
}

} // namespace dwe::app::first_run
