#include "dev_views.hpp"

#include <dwe/assets/content_check.hpp>
#include <dwe/assets/file_system.hpp>
#include <dwe/assets/pak.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/content/team_packs.hpp>
#include <dwe/core/fixed_step.hpp>
#include <dwe/core/log.hpp>
#include <dwe/debug/debug_ui.hpp>
#include <dwe/input/action_map.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/platform/platform.hpp>
#include <dwe/platform/window.hpp>
#include <dwe/render/renderer.hpp>
#include <dwe/rhi/device.hpp>
#include <dwe/script/script_vm.hpp>

#include <array>
#include <cstddef>
#include <cstdlib>
#include <memory>
#include <print>
#include <span>
#include <variant>
#include <vector>

#include "common.hpp"
#include "map_preview.hpp"
#include "model_viewer.hpp"
#include "platform/GameWindow.hpp"
#include "test_scene.hpp"

namespace dwe::app {
namespace {

constexpr std::array TestClearColor{0.08F, 0.10F, 0.14F, 1.0F};
// Black, like the bars around a map that is smaller than the window.
constexpr std::array MapClearColor{0.0F, 0.0F, 0.0F, 1.0F};

} // namespace

bool wantsDevView(const Options& options) {
  return options.testScene || options.modelViewer || !options.maps.empty();
}

int checkContentFolder(const std::filesystem::path& folder) {
  const assets::DiskFileSystem disk;
  const auto found = assets::findPacks(disk, folder);
  if (!found || found->packs.empty()) {
    core::logError("no packs in {}: {}", assets::pathText(folder),
                   found ? "no pack.yaml nor .pak" : found.error().message);
    return EXIT_FAILURE;
  }
  // A content folder holds the engine's own packs.
  const auto opened = assets::openPacks(disk, found->packs, assets::PackOrigin::Engine);
  if (!opened) {
    core::logError("cannot open the packs of {}: {}", assets::pathText(folder),
                   opened.error().message);
    return EXIT_FAILURE;
  }
  const auto stack = assets::VirtualFileSystem::mount(opened->locations);
  if (!stack) {
    core::logError("cannot mount {}: {}", assets::pathText(folder), stack.error().message);
    return EXIT_FAILURE;
  }
  const auto problems = assets::checkContent(*stack);
  for (const assets::ContentProblem& problem : problems) {
    std::println("{}: {}", problem.file, problem.message);
  }
  std::println("{} assets in {} packs, {} cannot be opened", stack->ids().size(),
               found->packs.size(), problems.size());
  return problems.empty() ? EXIT_SUCCESS : EXIT_FAILURE;
}

namespace {

// What a developer view draws: the render foundation's test scene or the model viewer, under the
// map preview if any.
struct DevContent {
  std::unique_ptr<TestScene> testScene;
  std::unique_ptr<ModelViewer> modelViewer;
  std::unique_ptr<MapPreview> mapPreview;
};

bool createScene(DevContent& content, render::Renderer& renderer, const Options& options) {
  if (options.modelViewer) {
    auto viewer = ModelViewer::create(
        renderer, options.content, dwe::content::teamPacksFolder() / "game", options.characters,
        {.chibi = options.chibi, .yaw = options.viewerYaw, .frame = options.viewerFrame});
    if (!viewer) {
      core::logError("{}", viewer.error().message);
      return false;
    }
    content.modelViewer = std::move(*viewer);
    return true;
  }
  auto scene = TestScene::create(renderer, options.textureChurn);
  if (!scene) {
    core::logError("{}", scene.error().message);
    return false;
  }
  content.testScene = std::move(*scene);
  return true;
}

bool createContent(DevContent& content, render::Renderer& renderer, const Options& options) {
  if (!createScene(content, renderer, options)) {
    return false;
  }
  if (options.maps.empty()) {
    return true;
  }
  auto preview =
      MapPreview::create(renderer, {.content = options.content,
                                    .mapIds = options.maps,
                                    .time = options.time.value_or(render::TimeOfDay::Day),
                                    .focus = options.focus});
  if (!preview) {
    core::logError("{}", preview.error().message);
    return false;
  }
  content.mapPreview = std::move(*preview);
  return true;
}

// The loop's parts: the debug overlay, the scripts and the input they share.
struct DevLoop {
  platform::Platform& platform;
  debug::DebugUi& debugUi;
  script::ScriptVm& scripts;
  input::InputState& input;
  DevContent& content;
};

// Whether an event belongs to the overlay: key presses while the console is typed into (except the
// one that closes it; releases still reach the game, so a key held when the console opened does
// not stay down) and clicks on the overlay.
bool takenByOverlay(const DevLoop& loop, const platform::Event& event) {
  const auto* key = std::get_if<platform::KeyChanged>(&event);
  if (key != nullptr && key->down && loop.debugUi.capturesKeyboard() &&
      !togglesConsole(loop.input.actionMap(), key->key)) {
    return true;
  }
  const auto* button = std::get_if<platform::MouseButtonChanged>(&event);
  return button != nullptr && button->down && loop.debugUi.capturesMouse();
}

// Polls the platform's events; false once the window asked to quit.
bool pumpEvents(DevLoop& loop, std::vector<platform::Event>& events) {
  bool running = true;
  events.clear();
  loop.platform.pollEvents(events, [&](const SDL_Event& raw) { loop.debugUi.handleRawEvent(raw); });
  for (const platform::Event& event : events) {
    if (std::holds_alternative<platform::QuitRequested>(event)) {
      running = false;
    }
    if (takenByOverlay(loop, event)) {
      continue;
    }
    loop.input.handle(event);
    if (loop.content.mapPreview && !loop.debugUi.capturesKeyboard()) {
      loop.content.mapPreview->handle(event);
    }
  }
  return running;
}

void runTicks(DevLoop& loop, int ticks) {
  for (int tick = 0; tick < ticks; ++tick) {
    if (loop.input.wasPressed("debug_console")) {
      loop.debugUi.toggle();
    }
    const std::array arguments{TickSeconds};
    if (auto result = loop.scripts.call("tick", arguments); !result) {
      core::logError("{}", result.error().message);
    }
    if (loop.content.mapPreview) {
      loop.content.mapPreview->tick(loop.input, TickSeconds);
    }
    loop.input.endTick();
  }
  loop.scripts.reloadChanged();
}

// The frame's drawers: the first `sceneCount` draw the scene, the rest the UI.
struct FrameDrawers {
  std::array<render::Drawer*, 2> drawers{};
  std::size_t sceneCount = 2;
};

FrameDrawers updateContent(DevContent& content, double frameSeconds, double sinceStart,
                           const render::Renderer& renderer) {
  if (content.mapPreview) {
    content.mapPreview->update(frameSeconds);
    return {
        .drawers = {&content.mapPreview->backgroundDrawer(), &content.mapPreview->layerDrawer()},
        .sceneCount = 2};
  }
  if (content.modelViewer) {
    content.modelViewer->update(sinceStart, renderer.targetExtent());
    return {.drawers = {&content.modelViewer->opaqueDrawer(),
                        &content.modelViewer->translucentDrawer()},
            .sceneCount = 2};
  }
  content.testScene->update(sinceStart);
  return {.drawers = {&content.testScene->sceneDrawer(), &content.testScene->uiDrawer()},
          .sceneCount = 1};
}

debug::Marker scriptMarker(const DevLoop& loop) {
  // The map preview draws its own marker in the world; the model viewer, none.
  const bool own = loop.content.mapPreview || loop.content.modelViewer;
  return {
      .x = static_cast<float>(loop.scripts.number("marker.x").value_or(0.0)),
      .y = static_cast<float>(loop.scripts.number("marker.y").value_or(0.0)),
      .radius = own ? 0.0F : static_cast<float>(loop.scripts.number("marker.radius").value_or(0.0)),
  };
}

// Draws one frame; false when there was nothing to draw into.
bool drawFrame(DevLoop& loop, render::Renderer& renderer, const FrameDrawers& frameDrawers,
               const debug::FrameStats& stats) {
  const std::span<render::Drawer* const> all{frameDrawers.drawers};
  const debug::Marker marker = scriptMarker(loop);
  return renderer.renderFrame({
      .clearColor = loop.content.mapPreview ? MapClearColor : TestClearColor,
      .scene = all.first(frameDrawers.sceneCount),
      .ui = all.subspan(frameDrawers.sceneCount),
      .overlay =
          [&](const rhi::Frame& frame) {
            loop.debugUi.draw(frame, stats, loop.input, loop.scripts, marker);
          },
      .post = nullptr,
  });
}

void runLoop(DevLoop& loop, render::Renderer& renderer) {
  core::FixedStep step{TickSeconds, MaxFrameSeconds};
  FpsCounter fps;
  std::vector<platform::Event> events;
  const double start = loop.platform.nowSeconds();
  double previous = start;
  while (pumpEvents(loop, events)) {
    const double now = loop.platform.nowSeconds();
    const double frameSeconds = now - previous;
    previous = now;
    fps.frame(now);
    const int ticks = step.advance(frameSeconds);
    runTicks(loop, ticks);
    const FrameDrawers drawers = updateContent(loop.content, frameSeconds, now - start, renderer);
    const bool drawn = drawFrame(loop, renderer, drawers,
                                 {
                                     .framesPerSecond = fps.framesPerSecond,
                                     .frameMilliseconds = frameSeconds * 1000.0,
                                     .ticksThisFrame = ticks,
                                 });
    // No frame means nothing to draw into, as with a window minimized to zero size. Sleep until
    // something happens instead of spinning. A minimized window is not skipped up front: some
    // drivers only finish the frames already presented when the next one is, and waiting on those
    // first would never return.
    if (!drawn) {
      loop.platform.waitForEvents(IdleWait);
    }
  }
}

} // namespace

int runDevView(const Options& options) {
  auto platform = platform::Platform::create();
  if (!platform) {
    core::logError("{}", platform.error().message);
    return EXIT_FAILURE;
  }
  auto window = openGameWindow(options);
  if (!window) {
    return EXIT_FAILURE;
  }
  auto device = rhi::Device::create(
      *window, {.validation = Validation, .vsync = true, .forceVulkan13 = options.forceVulkan13});
  if (!device) {
    core::logError("{}", device.error().message);
    return EXIT_FAILURE;
  }
  auto debugUi = debug::DebugUi::create(*window, **device);
  if (!debugUi) {
    core::logError("{}", debugUi.error().message);
    return EXIT_FAILURE;
  }
  (*debugUi)->mountContent(options.content);
  auto renderer = render::Renderer::create(**device);
  if (!renderer) {
    core::logError("{}", renderer.error().message);
    return EXIT_FAILURE;
  }
  DevContent content;
  if (!createContent(content, **renderer, options)) {
    return EXIT_FAILURE;
  }
  loadUserGamepadMappings();

  input::InputState input{input::defaultActionMap()};
  auto scripts = script::ScriptVm::create();
  if (!scripts) {
    core::logError("{}", scripts.error().message);
    return EXIT_FAILURE;
  }
  (*scripts)->bindInput(input);
#ifdef DWE_GAME_SCRIPTS
  if (auto loaded = (*scripts)->runFile(std::filesystem::path{DWE_GAME_SCRIPTS} / "main.lua");
      !loaded) {
    core::logError("{}", loaded.error().message);
  }
#endif
  DevLoop loop{.platform = *platform,
               .debugUi = **debugUi,
               .scripts = **scripts,
               .input = input,
               .content = content};
  runLoop(loop, **renderer);
  (*device)->waitIdle();
  return EXIT_SUCCESS;
}

} // namespace dwe::app
