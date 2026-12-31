#pragma once

#include <CoreError.hpp>
#include <DuelFigureDirector.hpp>
#include <Renderer.hpp>

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "card_duel/CardDuelActors.hpp"
#include "card_duel/figures/LiveFigure.hpp"

namespace dwe::ui {
class UiRenderer;
}

namespace dwe::app {

// The two creatures that stand on a duel table, live: their textures, which the UI knows by name
// from the start, and the director that has them act out the duel.
class DuelFigures final : public CardDuelActors {
public:
  // `files` must outlive it.
  static core::Result<std::unique_ptr<DuelFigures>>
  create(render::Renderer& renderer, ui::UiRenderer& uiRenderer,
         const assets::VirtualFileSystem& files,
         const std::function<void(render::ModelRenderer&)>& prepare);

  std::optional<std::array<CardDuelFigureView, 2>> open(const CardDuelCast& figures) override;
  void show() override { shown_ = director_.has_value(); }
  void happens(std::string_view event, std::size_t side, double seconds) override;
  void close() override;

  [[nodiscard]] std::vector<render::ModelRenderer*> models();
  void addScenes(double seconds, std::vector<render::TextureScene>& scenes);

private:
  DuelFigures(const assets::VirtualFileSystem& files,
              std::array<std::unique_ptr<LiveFigure>, 2> figures)
      : files_(&files), figures_(std::move(figures)) {}
  void act(const std::vector<game::card_duel::FigureNotes>& notes);
  [[nodiscard]] double now() const { return figures_[0]->acting()->now(); }

  const assets::VirtualFileSystem* files_;
  std::array<std::unique_ptr<LiveFigure>, 2> figures_;
  CardDuelCast cast_;
  std::optional<game::card_duel::FigureDirector> director_;
  bool shown_ = false;
  std::uint32_t seed_ = 0;
};

} // namespace dwe::app
