#pragma once

#include <FieldFeature.hpp>
#include <InputState.hpp>
#include <Platform.hpp>
#include <PlatformWindow.hpp>
#include <Renderer.hpp>
#include <ScreenSettings.hpp>
#include <ScriptVm.hpp>
#include <StoryState.hpp>
#include <Ui.hpp>

#include <filesystem>
#include <optional>

#include "frame_stats.hpp"

namespace dwe::game::fishing {
class Fishing;
} // namespace dwe::game::fishing

namespace dwe::app {

// What the driver reads and drives each frame. Everything but the scene outlives the driver.
struct AutotestHost {
  platform::Platform* platform = nullptr;
  platform::Window* window = nullptr;
  render::Renderer* renderer = nullptr;
  rhi::Device* device = nullptr;
  // The field of the game being played; nothing at the title screen.
  const FieldFeature* scene = nullptr;
  ui::Ui* ui = nullptr;
  const input::InputState* input = nullptr;
  FrameStats* stats = nullptr;
  script::ScriptVm* scripts = nullptr;
  // The partner's status as the status page shows it (partner.* settings), refreshed every frame,
  // menu open or not.
  const screens::ScreenSettings* partner = nullptr;
  // The story's triggers and variables (story.trigger.<n> and story.var.<n> settings); nothing
  // at the title screen.
  const game::story::StoryState* story = nullptr;
  // The water of a fishing map (fishing.strike setting); nothing off one.
  const game::fishing::Fishing* fishing = nullptr;
  // The saves folder (--saves), whose files a route counts (saves.files); nothing without one.
  std::optional<std::filesystem::path> saves;
};

} // namespace dwe::app
