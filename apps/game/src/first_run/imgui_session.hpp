#pragma once

#include <CoreError.hpp>
#include <Platform.hpp>
#include <PlatformWindow.hpp>
#include <RhiDevice.hpp>

#include <memory>
#include <string_view>

namespace dwe::app::first_run {

// Dear ImGui on the game's window and device, with the game pack's font and the CJK fonts the
// language needs first; taken down again when it goes.
class ImGuiSession {
public:
  static core::Result<std::unique_ptr<ImGuiSession>>
  create(platform::Window& window, rhi::Device& device, std::string_view language);

  ImGuiSession(const ImGuiSession&) = delete;
  ImGuiSession& operator=(const ImGuiSession&) = delete;
  ImGuiSession(ImGuiSession&&) = delete;
  ImGuiSession& operator=(ImGuiSession&&) = delete;
  ~ImGuiSession();

private:
  explicit ImGuiSession(rhi::Device& device) : device_{&device} {}

  rhi::Device* device_;
};

// A frame of the session: what is drawn between the two shows on the game's window.
void beginFrame();
void present(platform::Platform& platform, rhi::Device& device);

} // namespace dwe::app::first_run
