#pragma once

#include <CoreError.hpp>
#include <FigureStore.hpp>
#include <SessionSystem.hpp>

#include <memory>
#include <string_view>

namespace dwe::session {

namespace story_figure_api {
inline constexpr std::string_view FigureMoveTo = "figure_move_to";
inline constexpr std::string_view FigurePlace = "figure_place";
inline constexpr std::string_view ResetFigures = "reset_figures";
inline constexpr std::string_view FiguresMoving = "figures_moving";
inline constexpr std::string_view RideFigure = "ride_figure";
inline constexpr std::string_view LeaveFigure = "leave_figure";
inline constexpr std::string_view RidingFigure = "riding_figure";
} // namespace story_figure_api

// Where the maps' moved figures stand (apps/docs/formats/maps.md, "Figures"), for the field to
// follow. Its save section is `figures`, kept as it was read even when no mounted pack has those
// maps; a save without it starts with every figure at home.
class StoryFigures final : public SessionSystem {
public:
  static constexpr std::string_view SaveName = "figures";

  StoryFigures();
  ~StoryFigures() override;
  StoryFigures(const StoryFigures&) = delete;
  StoryFigures& operator=(const StoryFigures&) = delete;
  StoryFigures(StoryFigures&&) = delete;
  StoryFigures& operator=(StoryFigures&&) = delete;

  core::Result<void> addSaveSections(game::save::SaveSections& sections) override;
  core::Result<void> startNewGame(GameSession& session) override;

  [[nodiscard]] game::field::FigureStore& store() { return store_; }

private:
  class Serializer;

  game::field::FigureStore store_;
  std::unique_ptr<Serializer> serializer_;
};

} // namespace dwe::session
