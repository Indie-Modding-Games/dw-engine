#include "present/MenuFigures.hpp"

#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/log.hpp>
#include <dwe/game/partner/field_animation.hpp>
#include <dwe/platform/platform.hpp>
#include <dwe/render/upscale_cache.hpp>
#include <dwe/ui/ui.hpp>
#include <dwe/ui/ui_renderer.hpp>

#include <cstdlib>
#include <utility>

#include "common.hpp"
#include "core/display/GraphicsOptions.hpp"
#include "medal_sheet.hpp"
#include "menu_portraits.hpp"
#include "play/session/PlaySession.hpp"
#include "present/PlayerSpecies.hpp"
#include "save_indicator.hpp"

namespace dwe::app {
namespace {

// Binds a figure's texture for the UI; a figure the UI cannot show ends the run.
template <class Figure>
std::expected<void, int> bindFigure(ui::UiRenderer& uiRenderer, Figure& figure,
                                    std::string_view name, std::string_view what) {
  if (auto bound = uiRenderer.bindTexture(std::string{name}, figure.texture()); !bound) {
    core::logError("{}: {}", what, bound.error().message);
    return std::unexpected{EXIT_FAILURE};
  }
  return {};
}

} // namespace

std::expected<void, int>
MenuFigures::create(render::Renderer& renderer, ui::UiRenderer& uiRenderer,
                    const assets::VirtualFileSystem& files, const GraphicsOptions& graphics,
                    const std::shared_ptr<const render::UpscaleCache>& upscales) {
  // The menus' 3D figures take the models' texture filter and the cache before their first model.
  prepare_ = [graphics, upscales](render::ModelRenderer& models) {
    prepareModels(models, graphics, upscales);
  };
  if (auto made = createPortraits(renderer, uiRenderer, files); !made) {
    return made;
  }
  if (auto made = createSaveAndMedal(renderer, uiRenderer, files); !made) {
    return made;
  }
  // The map change's fade, subtracted from the scene before the UI is drawn (fade.c: renderFade).
  auto fade = render::ScreenFade::create(renderer);
  if (!fade) {
    core::logError("{}", fade.error().message);
    return std::unexpected{EXIT_FAILURE};
  }
  screenFade_.emplace(std::move(*fade));
  return {};
}

std::expected<void, int> MenuFigures::createPortraits(render::Renderer& renderer,
                                                      ui::UiRenderer& uiRenderer,
                                                      const assets::VirtualFileSystem& files) {
  if (auto portrait = PartnerPortrait::create(renderer); portrait) {
    portrait_ = std::move(*portrait);
    prepare_(portrait_->models());
    if (auto bound =
            bindFigure(uiRenderer, *portrait_, "runtime/partner-portrait", "Status portrait");
        !bound) {
      return bound;
    }
  } else {
    core::logWarning("Status portrait: {}", portrait.error().message);
  }
  portraitRaise_ = assets::loadRaiseTable(files, *assets::AssetId::parse("data/raise"));
  if (!portraitRaise_)
    core::logWarning("Status portrait: {}", portraitRaise_.error().message);
  // The partner's animation names (models/partner.yaml): the same clip ids for every species.
  portraitClips_ = assets::loadCharacterModel(files, *assets::AssetId::parse("models/partner"));
  if (!portraitClips_)
    core::logWarning("Status portrait: {}", portraitClips_.error().message);
  auto player = PartnerPortrait::create(renderer);
  if (!player) {
    core::logWarning("Player portrait: {}", player.error().message);
    return {};
  }
  playerPortrait_ = std::move(*player);
  prepare_(playerPortrait_->models());
  if (auto bound =
          bindFigure(uiRenderer, *playerPortrait_, "runtime/player-portrait", "Player portrait");
      !bound) {
    return bound;
  }
  const std::optional<std::string> species = playerSpecies(files);
  const auto* placement = portraitRaise_ && species ? portraitRaise_->find(*species) : nullptr;
  if (placement != nullptr) {
    if (auto loaded = playerPortrait_->load(files, *species, *placement); !loaded)
      core::logWarning("Player portrait: {}", loaded.error().message);
  } else {
    core::logWarning("Player portrait: missing tamer placement in raise table");
  }
  return {};
}

// The save indicator's figure (save_indicator.hpp), from the player's content; without it the
// indicator shows its text alone. The medal turns on the medals page (medal_figure.hpp); without it
// the page shows none.
std::expected<void, int> MenuFigures::createSaveAndMedal(render::Renderer& renderer,
                                                         ui::UiRenderer& uiRenderer,
                                                         const assets::VirtualFileSystem& files) {
  if (auto figure = SaveFigure::create(renderer); figure) {
    saveFigure_ = std::move(*figure);
    prepare_(saveFigure_->models());
    if (auto bound = bindFigure(uiRenderer, *saveFigure_, SaveFigureTexture, "Save figure");
        !bound) {
      return bound;
    }
    if (auto loaded = saveFigure_->load(files); !loaded) {
      core::logWarning("Save figure: {}", loaded.error().message);
    }
  } else {
    core::logWarning("Save figure: {}", figure.error().message);
  }
  if (auto figure = MedalFigure::create(renderer); figure) {
    medalFigure_ = std::move(*figure);
    prepare_(medalFigure_->models());
    if (auto bound = bindFigure(uiRenderer, *medalFigure_, MedalFigureTexture, "Medal figure");
        !bound) {
      return bound;
    }
    if (auto loaded = medalFigure_->load(files); !loaded) {
      core::logWarning("Medal figure: {}", loaded.error().message);
    }
  } else {
    core::logWarning("Medal figure: {}", figure.error().message);
  }
  return {};
}

std::vector<render::ModelRenderer*> MenuFigures::models() {
  std::vector<render::ModelRenderer*> found;
  for (auto* figure : {portrait_ ? &portrait_->models() : nullptr,
                       playerPortrait_ ? &playerPortrait_->models() : nullptr,
                       saveFigure_ ? &saveFigure_->models() : nullptr,
                       medalFigure_ ? &medalFigure_->models() : nullptr}) {
    if (figure != nullptr) {
      found.push_back(figure);
    }
  }
  return found;
}

// Loaded on the status page's first frame, its model and textures stalled the menu (#221). A new
// form comes in as the game starts (under its fade in) or evolves.
void MenuFigures::followPartner(PlaySession& play, const assets::VirtualFileSystem& files,
                                const platform::Platform& platform) {
  const std::string species = play.drawnPartnerSpecies();
  if (!portrait_ || species == portraitSpecies_) {
    return;
  }
  portraitSpecies_ = species;
  portrait_->clear();
  const auto* raise = portraitRaise_ ? portraitRaise_->find(species) : nullptr;
  // A form the ruleset's species patches add (the hidden content) is only in its table.
  std::optional<assets::RaiseTable> patched;
  if (raise == nullptr) {
    if (auto table = play.raiseTable(files); table) {
      patched = std::move(*table);
      raise = patched->find(species);
    }
  }
  if (raise == nullptr) {
    core::logWarning("Status portrait {}: no raise-table placement", species);
    return;
  }
  const double loadStart = platform.nowSeconds();
  if (auto loaded = portrait_->load(files, species, *raise, play.speciesScale(species)); !loaded)
    core::logWarning("Status portrait {}: {}", species, loaded.error().message);
  else
    core::logInfo("Status portrait {}: loaded in {:.1f} ms", species,
                  (platform.nowSeconds() - loadStart) * 1000.0);
}

void MenuFigures::addScenes(const FigureFrame& frame, ui::Ui& ui,
                            std::vector<render::TextureScene>& scenes) {
  if (frame.showingMovie) {
    return;
  }
  const MenuPortraits menu = MenuPortraits::read(ui, MedalCount);
  if (portrait_ && frame.play != nullptr && ui.isVisible("partner_menu") && menu.partner) {
    // An addition: the model plays its idle, or the gesture of its first need, as on the field.
    const auto animation = game::partner::statusAnimation(frame.play->partnerConditions());
    const auto clip =
        portraitClips_ ? portraitClips_->clipOf(game::partner::nameOf(animation)) : std::nullopt;
    portrait_->play(clip.value_or(0));
    scenes.push_back(portrait_->scene(frame.seconds));
  }
  if (playerPortrait_ && ui.isVisible("pause_menu") && menu.player)
    scenes.push_back(playerPortrait_->scene());
  // game_menu.c: renderMedalView draws the medal (renderDigiviceMedals) while the selected medal
  // is held: the page says which (pause_menu.medal).
  if (medalFigure_ && medalFigure_->loaded() && ui.isVisible("pause_menu") && menu.medal) {
    medalFigure_->show(*menu.medal);
    scenes.push_back(medalFigure_->scene(frame.seconds));
  }
  if (saveFigureLoaded() &&
      (frame.loading || (frame.play != nullptr && frame.play->saveIndicatorShown())))
    scenes.push_back(saveFigure_->scene(frame.seconds));
}

void MenuFigures::closeFigures() {
  portrait_.reset();
  playerPortrait_.reset();
  saveFigure_.reset();
  medalFigure_.reset();
}

} // namespace dwe::app
