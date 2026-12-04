#pragma once

#include <dwe/assets/character_model.hpp>
#include <dwe/assets/raise_table.hpp>
#include <dwe/render/renderer.hpp>
#include <dwe/render/screen_fade.hpp>

#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "medal_figure.hpp"
#include "partner_portrait.hpp"
#include "save_figure.hpp"

namespace dwe::assets {
class VirtualFileSystem;
}

namespace dwe::platform {
class Platform;
}

namespace dwe::render {
class UpscaleCache;
}

namespace dwe::ui {
class Ui;
class UiRenderer;
} // namespace dwe::ui

namespace dwe::app {

class PlaySession;
struct GraphicsOptions;

// What the frame's figures draw: whether a movie covers them and the frame's time.
struct FigureFrame {
  const PlaySession* play = nullptr;
  bool showingMovie = false;
  // A save is being loaded behind the save indicator.
  bool loading = false;
  double seconds = 0.0;
};

// The menus' 3D figures (the partner's and the player's portraits, the save indicator's figure,
// the medal) and the map change's fade over the scene, each drawn to a texture the UI shows.
class MenuFigures {
public:
  // Creates them; a figure that cannot be made leaves its page without it, but one made whose
  // texture the UI cannot bind ends the run.
  std::expected<void, int> create(render::Renderer& renderer, ui::UiRenderer& uiRenderer,
                                  const assets::VirtualFileSystem& files,
                                  const GraphicsOptions& graphics,
                                  const std::shared_ptr<const render::UpscaleCache>& upscales);

  [[nodiscard]] render::ScreenFade& fade() { return *screenFade_; }
  [[nodiscard]] bool saveFigureLoaded() const { return saveFigure_ && saveFigure_->loaded(); }
  // The models of the figures that exist, for the texture filter.
  [[nodiscard]] std::vector<render::ModelRenderer*> models();
  // The portrait follows the partner's form ahead of the status page.
  void followPartner(PlaySession& play, const assets::VirtualFileSystem& files,
                     const platform::Platform& platform);
  // The figures the menus show this frame (menu_portraits.hpp).
  void addScenes(const FigureFrame& frame, ui::Ui& ui, std::vector<render::TextureScene>& scenes);
  // The autotest's teardown: the figures go before the UI's renderer, the fade after it.
  void closeFigures();
  void closeFade() { screenFade_.reset(); }

private:
  std::expected<void, int> createPortraits(render::Renderer& renderer, ui::UiRenderer& uiRenderer,
                                           const assets::VirtualFileSystem& files);
  std::expected<void, int> createSaveAndMedal(render::Renderer& renderer,
                                              ui::UiRenderer& uiRenderer,
                                              const assets::VirtualFileSystem& files);

  std::function<void(render::ModelRenderer&)> prepare_;
  std::unique_ptr<PartnerPortrait> portrait_;
  core::Result<assets::RaiseTable> portraitRaise_ = core::fail("not loaded");
  std::string portraitSpecies_;
  core::Result<assets::CharacterModel> portraitClips_ = core::fail("not loaded");
  std::unique_ptr<PartnerPortrait> playerPortrait_;
  std::unique_ptr<SaveFigure> saveFigure_;
  std::unique_ptr<MedalFigure> medalFigure_;
  std::optional<render::ScreenFade> screenFade_;
};

} // namespace dwe::app
