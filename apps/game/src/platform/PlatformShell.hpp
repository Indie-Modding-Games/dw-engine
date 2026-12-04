#pragma once

#include <LoadReport.hpp>
#include <dwe/content/game_content.hpp>
#include <dwe/debug/debug_ui.hpp>
#include <dwe/platform/window.hpp>
#include <dwe/render/renderer.hpp>
#include <dwe/rhi/device.hpp>
#include <dwe/ui/ui_renderer.hpp>

#include <expected>
#include <memory>
#include <optional>

#include "core/content/CatalogInUse.hpp"

namespace dwe::platform {
class Platform;
}

namespace dwe::app {

struct Options;
struct UserConfig;

// A start step that ends the run gives the process's exit code.
using StartStep = std::expected<void, int>;

// The menu's display settings, published to the UI so its pages show the current state.
struct DisplayState {
  bool fullscreen = false;
  double uiScale = 1.0;
  bool vsync = true;
};

// The window, the GPU and what draws on it, and the content they show, opened in that order and
// closed in the reverse one.
class PlatformShell {
public:
  // Opens everything up to the UI's renderer; the first start asks for the disc (first_run/) and a
  // launcher's run (`launcherRun`) takes its hand-off before the content mounts.
  StartStep open(platform::Platform& platform, Options& options, UserConfig& config,
                 bool launcherRun);

  [[nodiscard]] platform::Window& window() { return *window_; }
  [[nodiscard]] rhi::Device& device() { return *device_; }
  [[nodiscard]] debug::DebugUi& debugUi() { return *debugUi_; }
  [[nodiscard]] render::Renderer& renderer() { return *renderer_; }
  [[nodiscard]] content::GameContent& content() { return *content_; }
  [[nodiscard]] const assets::VirtualFileSystem& files() const { return content_->files(); }
  [[nodiscard]] localization::Catalog& texts() { return texts_->texts(); }
  [[nodiscard]] ui::UiRenderer& uiRenderer() { return *uiRenderer_; }
  [[nodiscard]] DisplayState& display() { return display_; }
  // What the run left out or replaced while loading (D11), kept in --load-report.
  [[nodiscard]] modules::LoadReport& loadReport() { return loadReport_; }
  // The autotest's teardown, before the run is judged and once the figures, the fade and the movies
  // are gone: the UI's renderer, the renderer, the tools' UI and the device.
  void close();

private:
  StartStep openContent(Options& options, const UserConfig& config);

  std::optional<platform::Window> window_;
  DisplayState display_;
  std::unique_ptr<rhi::Device> device_;
  std::unique_ptr<debug::DebugUi> debugUi_;
  std::unique_ptr<render::Renderer> renderer_;
  modules::LoadReport loadReport_;
  std::unique_ptr<content::GameContent> content_;
  std::optional<CatalogInUse> texts_;
  std::unique_ptr<ui::UiRenderer> uiRenderer_;
};

} // namespace dwe::app
