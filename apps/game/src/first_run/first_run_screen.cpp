#include "first_run_screen.hpp"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>

#include <algorithm>
#include <ranges>
#include <variant>

#include "FirstRunPanel.hpp"
#include "imgui_session.hpp"

namespace dwe::app::first_run {

FirstRunScreen::FirstRunScreen(platform::Platform& platform, platform::Window& window,
                               rhi::Device& device, const std::optional<std::string>& language)
    : platform_{&platform}, window_{&window}, device_{&device}, language_{language},
      disc_{window, driver_} {}

core::Result<std::optional<std::filesystem::path>> FirstRunScreen::run() {
  const auto session = ImGuiSession::create(*window_, *device_, language_.texts().language());
  if (!session) {
    return std::unexpected{session.error()};
  }
  for (;;) {
    const bool quit = takeEvents();
    const bool working = driver_.working();
    if (quit) {
      // Leaving stops a running install and removes what it wrote (DiscInstall's destructor).
      return std::optional<std::filesystem::path>{};
    }
    if (auto installed = driver_.poll()) {
      return installed;
    }
    const DiscStepInput input = drawFrame(working);
    if (input.install && !working) {
      driver_.begin(disc_.typed());
    }
    if (input.leave || (!working && ImGui::IsKeyPressed(ImGuiKey_Escape, false))) {
      return std::optional<std::filesystem::path>{};
    }
    present(*platform_, *device_);
  }
}

bool FirstRunScreen::takeEvents() {
  events_.clear();
  platform_->pollEvents(events_, [&](const SDL_Event& raw) {
    ImGui_ImplSDL3_ProcessEvent(&raw);
    if (raw.type == SDL_EVENT_DROP_FILE && raw.drop.data != nullptr) {
      disc_.setPath(raw.drop.data);
    }
  });
  disc_.takePicked();
  return std::ranges::any_of(events_, [](const platform::Event& event) {
    return std::holds_alternative<platform::QuitRequested>(event);
  });
}

DiscStepInput FirstRunScreen::drawFrame(bool working) {
  beginFrame();
  beginPanel();
  DiscStepInput input;
  if (language_.choosing()) {
    if (language_.drawStep()) {
      disc_.focusPath();
    }
  } else {
    input = disc_.draw(language_.texts(), working);
    language_.drawCombo();
  }
  ImGui::End();
  return input;
}

} // namespace dwe::app::first_run
