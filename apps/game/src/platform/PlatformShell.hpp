#pragma once

#include <DebugUi.hpp>
#include <GameContent.hpp>
#include <LoadReport.hpp>
#include <PlatformWindow.hpp>
#include <Renderer.hpp>
#include <RhiDevice.hpp>
#include <UiRenderer.hpp>

#include <expected>
#include <memory>
#include <optional>

#include "core/content/CatalogInUse.hpp"
#include "core/ui/UiStage.hpp"
#include "platform/DisplayState.hpp"

namespace dwe::platform {
class Platform;
}

namespace dwe::assets {
class PakFileSystem;
}

namespace dwe::app {

struct Options;
struct UserConfig;

// A start step that ends the run gives the process's exit code.
using StartStep = std::expected<void, int>;

// The window, the GPU and what draws on it, and the content they show, opened in that order and
// closed in the reverse one.
class PlatformShell {
public:
  // Opens everything up to the UI's renderer; the first start asks for the disc (first_run/) and a
  // launcher's run (`launcherRun`) takes its hand-off before the content mounts. Gives the clips
  // smooth motion draws the base pack's species with (drawn_clips/), if it has them.
  StartStep open(platform::Platform& platform, Options& options, UserConfig& config,
                 bool launcherRun, std::shared_ptr<const assets::PakFileSystem>& drawnClips);

  [[nodiscard]] platform::Window& window() { return *window_; }
  [[nodiscard]] rhi::Device& device() { return *device_; }
  [[nodiscard]] debug::DebugUi& debugUi() { return *debugUi_; }
  [[nodiscard]] render::Renderer& renderer() { return *renderer_; }
  [[nodiscard]] content::GameContent& content() { return *content_; }
  [[nodiscard]] localization::Catalog& texts() { return texts_->texts(); }
  [[nodiscard]] ui::UiRenderer& uiRenderer() { return *uiRenderer_; }
  [[nodiscard]] DisplayState& display() { return display_; }
  // What the run left out or replaced while loading (D11), kept in --load-report.
  [[nodiscard]] modules::LoadReport& loadReport() { return loadReport_; }
  // The autotest's teardown, before the run is judged and once the figures, the fade and the movies
  // are gone: the UI's renderer, the renderer, the tools' UI and the device.
  void close();

private:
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

// What the UI runs over, all of it open until the shell closes.
[[nodiscard]] UiStage uiStage(PlatformShell& shell);

} // namespace dwe::app
