#include <CoreLog.hpp>
#include <Field.hpp>
#include <FieldGrid.hpp>
#include <FigurePushes.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

#include "figures/FigureCells.hpp"
#include "motion/GroundMath.hpp"

namespace dwe::game::field {

namespace {

// Within about a sixth of a turn of the step.
constexpr float LeastAlong = 0.8F;

// How long a push asked for waits for the figure to set off, in frames of the original: whoever
// decides may be another computer, and may say no without a word.
constexpr std::int32_t AnswerFrames = 60;

// Whether a cell takes the player off the map or may: an exit, or a script's step cell.
bool leavesMap(const Field& field, std::uint8_t value) {
  const TriggerBands& bands = field.rules().triggers;
  return bands.step.contains(value) || bands.exits.contains(value);
}

// The map's grid as it will be with a push done and every slide over.
assets::MapCollision gridAfter(const Field& field, const FigurePush& push) {
  assets::MapCollision grid = field.terrain().collision();
  for (const assets::CollisionCell cell : assets::MapCollision::cells()) {
    grid.setValue(cell, field.terrain().solid().valueAt(cell));
  }
  for (const FigureOnMap& figure : field.stage().figures().all()) {
    const glm::vec3 there = figure.key == push.figure ? worldAt(figure, push.point) : figure.target;
    for (const assets::CollisionCell cell :
         cellsUnder(there, static_cast<float>(figure.figure.radius))) {
      if (assets::MapCollision::contains(cell)) {
        grid.setValue(cell, assets::MapCollision::BlockedBit);
      }
    }
  }
  return grid;
}

std::vector<assets::CollisionCell> waysOut(const Field& field) {
  std::vector<assets::CollisionCell> cells;
  for (const assets::CollisionCell cell : assets::MapCollision::cells()) {
    if (leavesMap(field, field.terrain().solid().valueAt(cell))) {
      cells.push_back(cell);
    }
  }
  return cells;
}

std::vector<glm::vec3> playersOf(const Field& field) {
  const entt::registry& registry = field.bodies().world->registry();
  std::vector<glm::vec3> players{field.actors().host().state().position};
  for (const GuestPlayer& guest : field.actors().guests().players()) {
    players.push_back(registry.get<scene::Transform>(guest.entity).position);
  }
  return players;
}

} // namespace

void FigurePushes::clear() {
  lean_.reset();
  leaned_ = 0;
  asked_.reset();
  landing_.clear();
}

std::optional<FigurePush> FigurePushes::takeAsked() {
  return std::exchange(asked_, std::nullopt);
}

void FigurePushes::tick(std::int32_t frames, glm::vec2 heading) {
  land(frames);
  if (const std::optional<FigurePush> lean = leanedOn(heading); lean != lean_) {
    lean_ = lean;
    leaned_ = 0;
  }
  leaned_ += frames;
  if (!lean_ || leaned_ < LeanFrames) {
    return;
  }
  leaned_ = 0;
  if (!isFree(*lean_)) {
    return;
  }
  ask(*lean_, field_->stage().figures().find(lean_->figure)->figure.push.section);
}

void FigurePushes::ask(const FigurePush& push, std::int32_t section) {
  asked_ = push;
  std::erase_if(landing_,
                [&push](const Landing& landing) { return landing.push.figure == push.figure; });
  landing_.push_back({.push = push, .section = section, .waited = 0});
}

bool FigurePushes::canLand(const FigurePush& push) const {
  const FigureOnMap& figure = *field_->stage().figures().find(push.figure);
  const auto under =
      cellsUnder(worldAt(figure, push.point), static_cast<float>(figure.figure.radius));
  return field_->stage().figures().fits(figure, push.point) &&
         std::ranges::none_of(under, [this](assets::CollisionCell cell) {
           return leavesMap(*field_, field_->terrain().solid().valueAt(cell));
         });
}

bool FigurePushes::shutsNobodyIn(const FigurePush& push) const {
  const std::vector<assets::CollisionCell> out = waysOut(*field_);
  const float radius = field_->rules().player.radius;
  const auto anywhere = [](assets::CollisionCell) { return true; };
  const assets::MapCollision after = gridAfter(*field_, push);
  return std::ranges::all_of(playersOf(*field_), [&](glm::vec3 player) {
    return !findPath(after, player, out, radius, anywhere).empty() ||
           findPath(field_->terrain().collision(), player, out, radius, anywhere).empty();
  });
}

std::optional<FigurePush> FigurePushes::leanedOn(glm::vec2 heading) const {
  if (heading == glm::vec2{0.0F}) {
    return std::nullopt;
  }
  const glm::vec3 player = field_->actors().host().state().position;
  std::optional<FigurePush> best;
  float most = LeastAlong;
  for (const FigureOnMap& figure : field_->stage().figures().all()) {
    if (field_->stage().riders().taken(figure.key)) {
      continue;
    }
    const auto radius = static_cast<float>(figure.figure.radius);
    const glm::vec2 toward = ground(figure.position - player);
    // The cells it blocks stop the player up to a cell before its circle.
    const float reach = radius + field_->rules().player.radius + assets::CollisionCellSize;
    for (const glm::ivec2 step : figure.figure.push.steps) {
      const glm::ivec2 point = figure.point() + step;
      const glm::vec2 way = glm::normalize(ground(worldAt(figure, point) - figure.target));
      const float ahead = glm::dot(toward, way);
      const float aside = std::abs((toward.x * way.y) - (toward.y * way.x));
      const float along = glm::dot(heading, way);
      if (!figure.sliding() && ahead > 0.0F && ahead <= reach && aside < radius && along > most) {
        most = along;
        best = FigurePush{.figure = figure.key, .point = point};
      }
    }
  }
  return best;
}

bool FigurePushes::isFree(const FigurePush& push) const {
  const Figures& figures = field_->stage().figures();
  const FigureOnMap& figure = *figures.find(push.figure);
  const glm::ivec2 from = figure.point();
  const auto length = glm::length(glm::vec2{push.point - from});
  const auto parts = static_cast<std::int32_t>(std::ceil(length / assets::CollisionCellSize)) * 2;
  // The player leaning on it is still against it at the first one.
  for (std::int32_t part = 2; part < parts; ++part) {
    if (!figures.fits(figure, from + ((push.point - from) * part / parts))) {
      return false;
    }
  }
  return canLand(push) && shutsNobodyIn(push);
}

void FigurePushes::land(std::int32_t frames) {
  const Figures& figures = field_->stage().figures();
  std::erase_if(landing_, [&](Landing& landing) {
    const FigureOnMap* figure = figures.find(landing.push.figure);
    const bool answered =
        figure != nullptr && (figure->sliding() || figure->point() == landing.push.point);
    landing.waited = answered ? 0 : landing.waited + frames;
    return landing.waited > AnswerFrames;
  });
  CellEvents& events = field_->triggers().events();
  const auto landed = std::ranges::find_if(landing_, [&figures](const Landing& landing) {
    const FigureOnMap* figure = figures.find(landing.push.figure);
    return figure != nullptr && !figure->sliding() && figure->point() == landing.push.point;
  });
  if (landed == landing_.end() || events.confirmSection()) {
    return;
  }
  core::logDebug("field: figure {} landed on ({}, {})", landed->push.figure, landed->push.point.x,
                 landed->push.point.y);
  if (landed->section != 0) {
    events.confirm(landed->section);
  }
  landing_.erase(landed);
}

} // namespace dwe::game::field
