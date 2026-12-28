#include <map/MapPieceState.hpp>
#include <map/PieceOpenings.hpp>

#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <utility>

namespace dwe::render {

namespace {

// Seconds to open, and to close.
constexpr float OpenTime = 0.25F;
// How much of all that is over a character is left at its middle, and from which part of the radius
// on it grows back.
constexpr float LeastLeft = 0.4F;
constexpr float ClearFrom = 0.45F;
// How much nearer than the feet a piece is before it is in front, in view depth.
constexpr float InFront = 40.0F;
// The part of the body that is its head, and how much of that is covered before the pieces open and
// until they close.
constexpr float HeadPart = 1.0F / 3.0F;
constexpr float HiddenFrom = 0.2F;
constexpr float SeenAgain = 0.1F;

float distanceTo(const PixelRect& box, glm::vec2 pixel) {
  return glm::length(pixel - glm::clamp(pixel, box.origin, box.origin + box.size));
}

} // namespace

bool mayOpen(const assets::MapPiece& piece) {
  const bool story = piece.tie != assets::MapTie{} || piece.trigger || !piece.faces.empty();
  const bool always = piece.rest.y <= 0.0F && std::ranges::all_of(piece.hours, std::identity{});
  return !story && always && !piece.glow && piece.move != assets::MapPieceMove::Turn;
}

void PieceOpenings::clear() {
  fronts_.clear();
  figures_ = {};
  fresh_ = true;
}

void PieceOpenings::add(PieceCover cover, float depth) {
  fronts_.push_back({.cover = std::move(cover), .depth = depth});
}

std::optional<PieceOpenings::Figure> PieceOpenings::figureOf(const MapStander& stander,
                                                             const MapCamera& camera) {
  const auto feet = camera.projectToBackground(stander.feet);
  const auto top = camera.projectToBackground(stander.feet + glm::vec3{0.0F, stander.height, 0.0F});
  if (!feet || !top || stander.height <= 0.0F) {
    return std::nullopt;
  }
  const float width = stander.width * camera.desc().focalLength / feet->viewDepth;
  const float height = std::abs(feet->pixel.y - top->pixel.y);
  // What is out of the picture is not seen anyway.
  const glm::vec2 first = glm::max(top->pixel - glm::vec2{width * 0.5F, 0.0F}, 0.0F);
  const glm::vec2 last =
      glm::min(feet->pixel + glm::vec2{width * 0.5F, 0.0F}, camera.desc().backgroundSize);
  if (first.x >= last.x || first.y >= last.y) {
    return std::nullopt;
  }
  return Figure{
      .head = {.origin = first, .size = {last.x - first.x, (last.y - first.y) * HeadPart}},
      .middle = (feet->pixel + top->pixel) * 0.5F,
      .radius = std::max(ClearRadius, height),
      .depth = feet->viewDepth};
}

bool PieceOpenings::hides(const Figure& figure) const {
  float covered = 0.0F;
  for (const Front& front : fronts_) {
    if (front.depth < figure.depth - InFront) {
      covered += front.cover.over(figure.head);
    }
  }
  return covered >= (figure.hidden ? SeenAgain : HiddenFrom);
}

void PieceOpenings::update(double seconds, const MapStanders& standers, const MapCamera& camera) {
  const bool fresh = std::exchange(fresh_, false);
  for (std::size_t who = 0; who < standers.size(); ++who) {
    Figure& figure = figures_[who];
    const std::optional<MapStander>& stander = standers[who];
    const auto now = stander ? figureOf(*stander, camera) : std::nullopt;
    if (now) {
      const bool hidden = figure.hidden;
      figure = *now;
      figure.hidden = hidden;
    }
    figure.hidden = now.has_value() && hides(figure);
    float layers = 0.0F;
    for (Front& front : fronts_) {
      const bool wanted = figure.hidden && front.depth < figure.depth - InFront &&
                          distanceTo(front.cover.box(), figure.middle) < figure.radius;
      float& open = front.open[who];
      open = eased(open, wanted, fresh ? OpenTime : seconds, OpenTime);
      layers += open > 0.0F ? open * front.cover.over(figure.head) : 0.0F;
    }
    // Several, one over another, leave together what one alone would.
    figure.least = 1.0F - std::pow(1.0F - LeastLeft, 1.0F / std::max(layers, 1.0F));
  }
}

bool PieceOpenings::opened(std::size_t piece) const {
  return std::ranges::any_of(fronts_[piece].open, [](float open) { return open > 0.0F; });
}

float PieceOpenings::leftAt(std::size_t piece, glm::vec2 pixel) const {
  float left = 1.0F;
  for (std::size_t who = 0; who < figures_.size(); ++who) {
    const Figure& figure = figures_[who];
    const float away = glm::length(pixel - figure.middle) / figure.radius;
    const float there = glm::mix(figure.least, 1.0F, glm::smoothstep(ClearFrom, 1.0F, away));
    const float open = glm::smoothstep(0.0F, 1.0F, fronts_[piece].open[who]);
    left = std::min(left, glm::mix(1.0F, there, open));
  }
  return left;
}

} // namespace dwe::render
