#pragma once

#include <DebugUi.hpp>
#include <Platform.hpp>
#include <Renderer.hpp>

#include <span>
#include <vector>

#include "flow/PlayFlow.hpp"
#include "loop/FrameState.hpp"

namespace dwe::app {

class FrameClock;
class GraphicsChanger;
class MapOverlay;
class MenuFigures;
class MoviePlayer;
class NewGameFlow;
class PlatformShell;
class VersusLink;
struct TouchControls;

// Draws the frame: the scene (a movie, the field, the interview or the versus arena), the UI over
// it, the menus' figures and the debug overlay.
class FramePresenter {
public:
  struct Deps {
    platform::Platform& platform;
    PlatformShell& shell;
    const assets::VirtualFileSystem& files;
    const input::InputState& input;
    script::ScriptVm& scripts;
    ui::Ui& ui;
    PlayFlow& flow;
    MoviePlayer& movies;
    NewGameFlow& newGame;
    VersusLink& versus;
    const GraphicsChanger& graphics;
    MenuFigures& figures;
    MapOverlay& overlay;
    TouchControls& touch;
    const FrameClock& clock;
  };

  FramePresenter(const Deps& deps, FrameState& state) : deps_{deps}, state_{state} {}

  // Whether the frame was drawn (a minimized window draws nothing).
  [[nodiscard]] bool present(bool loading);

private:
  struct SceneDrawers {
    std::span<render::Drawer* const> scene;
    render::Drawer* post = nullptr;
    // Drawn at the window's own size whatever the field's.
    bool full = false;
  };

  void filterTextures();
  [[nodiscard]] SceneDrawers sceneDrawers(bool showingMovie);
  [[nodiscard]] std::vector<render::TextureScene> textureScenes(bool showingMovie, bool loading);

  Deps deps_;
  FrameState& state_;
  debug::FrameStats overlayStats_{};
  std::array<render::Drawer*, 1> movieDrawers_{};
};

} // namespace dwe::app
