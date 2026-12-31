#include "card_duel/figures/DuelFigures.hpp"

#include <CoreLog.hpp>
#include <UiRenderer.hpp>
#include <VirtualFileSystem.hpp>

#include <chrono>
#include <string>
#include <utility>

namespace dwe::app {

namespace {

constexpr std::array<std::string_view, 2> TextureNames{"runtime/duel-figure-you",
                                                       "runtime/duel-figure-rival"};

} // namespace

core::Result<std::unique_ptr<DuelFigures>>
DuelFigures::create(render::Renderer& renderer, ui::UiRenderer& uiRenderer,
                    const assets::VirtualFileSystem& files,
                    const std::function<void(render::ModelRenderer&)>& prepare) {
  std::array<std::unique_ptr<LiveFigure>, 2> figures;
  for (std::size_t side = 0; side < figures.size(); ++side) {
    auto figure = LiveFigure::create(renderer, prepare);
    if (!figure) {
      return std::unexpected{figure.error()};
    }
    figures[side] = std::move(*figure);
  }
  for (std::size_t side = 0; side < figures.size(); ++side) {
    if (auto bound = uiRenderer.bindTexture(std::string{TextureNames[side]},
                                            figures[side]->stage().figure().texture());
        !bound) {
      return std::unexpected{bound.error()};
    }
  }
  return std::unique_ptr<DuelFigures>{new DuelFigures{files, std::move(figures)}};
}

std::optional<std::array<CardDuelFigureView, 2>> DuelFigures::open(const CardDuelCast& figures) {
  close();
  const auto start = std::chrono::steady_clock::now();
  cast_ = figures;
  std::array<game::card_duel::FigureCast, 2> cast;
  std::array<CardDuelFigureView, 2> views;
  for (std::size_t side = 0; side < figures_.size(); ++side) {
    LiveFigure& figure = *figures_[side];
    const auto& creature = cast_.creatures[side];
    if (auto loaded = figure.load(*files_, cast_.table, side, creature ? &*creature : nullptr,
                                  (++seed_ * 7919U));
        !loaded) {
      core::logWarning("[card_duel] figure {}: {}", cast_.table.places[side].species,
                       loaded.error().message);
      close();
      return std::nullopt;
    }
    animation::FigureActing* acting = figure.acting();
    cast[side] = {
        .creature = creature ? &*creature : nullptr,
        .world = cast_.table.places[side].world,
        .head = acting->headAtRest(),
        .length = [acting](const animation::ActingNote& note) { return acting->lengthOf(note); }};
    views[side] = {.texture = std::string{TextureNames[side]}, .place = figure.region()};
  }
  director_.emplace(cast_.acts, std::move(cast), seed_);
  core::logInfo(
      "[card_duel] figures {} and {} ready in {:.1f} ms", cast_.table.places[0].species,
      cast_.table.places[1].species,
      std::chrono::duration<double, std::milli>{std::chrono::steady_clock::now() - start}.count());
  return views;
}

void DuelFigures::happens(std::string_view event, std::size_t side, double seconds) {
  if (shown_) {
    act(director_->happens(event, side, now() + seconds, now()));
  }
}

void DuelFigures::act(const std::vector<game::card_duel::FigureNotes>& notes) {
  for (const game::card_duel::FigureNotes& told : notes) {
    animation::FigureActing& acting = *figures_[told.side]->acting();
    acting.settle(told.clearAt);
    for (const animation::ActingNote& note : told.notes) {
      acting.add(note);
    }
  }
}

void DuelFigures::close() {
  shown_ = false;
  director_.reset();
  for (const auto& figure : figures_) {
    figure->unload();
  }
}

std::vector<render::ModelRenderer*> DuelFigures::models() {
  std::vector<render::ModelRenderer*> found;
  for (const auto& figure : figures_) {
    found.push_back(&figure->stage().figure().models());
  }
  return found;
}

void DuelFigures::addScenes(double seconds, std::vector<render::TextureScene>& scenes) {
  if (!shown_) {
    return;
  }
  act(director_->rest(now()));
  for (const auto& figure : figures_) {
    figure->draw(seconds, scenes);
  }
}

} // namespace dwe::app
