#pragma once

#include <dwe/game/story/story_state.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/platform/platform.hpp>
#include <dwe/platform/window.hpp>
#include <dwe/render/renderer.hpp>
#include <dwe/screens/screen_settings.hpp>
#include <dwe/script/script_vm.hpp>
#include <dwe/ui/ui.hpp>

#include <filesystem>
#include <optional>

#include "field/FieldFeature.hpp"
#include "frame_stats.hpp"

namespace dwe::app {

// What the driver reads and drives each frame. Everything but the scene outlives the driver.
struct AutotestHost {
  platform::Platform* platform = nullptr;
  platform::Window* window = nullptr;
  render::Renderer* renderer = nullptr;
  rhi::Device* device = nullptr;
  // The field of the game being played; nothing at the title screen.
  const FieldFeature* scene = nullptr;
  const ui::Ui* ui = nullptr;
  const input::InputState* input = nullptr;
  FrameStats* stats = nullptr;
  script::ScriptVm* scripts = nullptr;
  // The partner's status as the status page shows it (partner.* settings), refreshed every frame,
  // menu open or not.
  const screens::ScreenSettings* partner = nullptr;
  // The story's triggers and variables (story.trigger.<n> and story.var.<n> settings); nothing
  // at the title screen.
  const game::story::StoryState* story = nullptr;
  // The saves folder (--saves), whose files a route counts (saves.files); nothing without one.
  std::optional<std::filesystem::path> saves;
};

} // namespace dwe::app
