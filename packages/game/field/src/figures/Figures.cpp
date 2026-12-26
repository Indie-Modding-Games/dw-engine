#include <CoreLog.hpp>
#include <Field.hpp>
#include <FieldGrid.hpp>
#include <FigureStore.hpp>
#include <Figures.hpp>
#include <NpcValues.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

#include "figures/FigureCells.hpp"
#include "motion/Bodies.hpp"
#include "motion/GroundMath.hpp"

namespace dwe::game::field {

namespace {

bool flies(const FigureOnMap& figure) {
  return figure.sliding() && figure.figure.hop > 0;
}

bool clearOfCharacters(const Field& field, const FigureOnMap& figure, glm::vec3 there) {
  const auto radius = static_cast<float>(figure.figure.radius);
  const auto touches = [&](glm::vec2 centre, float half) {
    return glm::length(centre - ground(there)) < radius + half;
  };
  const auto& guests = field.actors().guests().players();
  const FigureOnMap* ridden = field.stage().ride().figure();
  const bool carriesPlayer = ridden != nullptr && ridden->key == figure.key;
  return std::ranges::none_of(bodiesOf(field),
                              [&](const Body& body) {
                                const GroundSquare square = squareOf(field, body);
                                return !(carriesPlayer && body.who == PlayerWho) &&
                                       touches(square.centre, square.half);
                              }) &&
         std::ranges::none_of(guests, [&](const GuestPlayer& guest) {
           const auto& at =
               field.bodies().world->registry().get<scene::Transform>(guest.entity).position;
           return field.stage().riders().figureUnder(guest.id) != figure.key &&
                  touches(ground(at), field.rules().player.radius);
         });
}

// The player, unless he rides one, and the partner out of the figures.
void stepAside(Field& field) {
  const FieldBodies& bodies = field.bodies();
  for (const scene::Entity entity : {bodies.player, bodies.partner}) {
    if (entity == bodies.player && field.stage().ride().riding()) {
      continue;
    }
    auto& transform = bodies.world->registry().get<scene::Transform>(entity);
    const glm::vec3 free = field.stage().figures().besideFigures(transform.position);
    if (free != transform.position) {
      scene::place(transform, free, transform.yaw);
    }
  }
}

} // namespace

glm::ivec2 FigureOnMap::point() const {
  const OriginalPoint at = originalPointOf(target);
  return {at.x, at.z};
}

glm::vec3 FigureOnMap::raised() const {
  const float way = groundDistance(from, target);
  if (figure.hop == 0 || !sliding() || way <= 0.0F) {
    return position;
  }
  const float done = groundDistance(from, position) / way;
  const float height = 4.0F * static_cast<float>(figure.hop) * done * (1.0F - done);
  return position + glm::vec3{0.0F, height, 0.0F};
}

scene::Pose FigureOnMap::seatAt(glm::vec3 at) const {
  const float yaw = assets::yawFromOriginal(figure.rotation);
  const glm::vec3 seat = assets::toWorldPosition(figure.ride->seat);
  const glm::vec3 ahead = assets::forwardOfYaw(yaw);
  const glm::vec3 side{ahead.z, 0.0F, -ahead.x};
  return {.position = at + (side * seat.x) + (ahead * seat.z) + glm::vec3{0.0F, seat.y, 0.0F},
          .yaw = yaw};
}

void Figures::enter(const assets::MapDocument& map) {
  kept_.map = assets::figuresMapOf(map);
  figures_.clear();
  for (const assets::MapFigure& figure : map.figures) {
    const glm::vec3 home = assets::toWorldPosition(figure.position);
    figures_.push_back({.figure = figure,
                        .key = assets::figureKeyOf(figure.id),
                        .position = home,
                        .target = home,
                        .from = home,
                        .drawnLast = home});
  }
  const auto stand = [this](FigureOnMap& figure, glm::vec3 there) {
    figure.position = there;
    figure.target = there;
    figure.drawnLast = there;
    remember(figure);
  };
  // A copy: what no longer holds leaves the store on the way.
  const FigureStore::Places left =
      kept_.store != nullptr ? kept_.store->of(kept_.map) : FigureStore::Places{};
  for (FigureOnMap& figure : figures_) {
    if (const auto place = left.find(figure.key); place != left.end()) {
      stand(figure, figure.figure.stays ? worldAt(figure, place->second) : figure.home());
    }
  }
  // Once all stand: one may be where another began. Whoever has no room there goes home, and that
  // may take the room of the next.
  const auto noRoom = [this](const FigureOnMap& figure) {
    return figure.target != figure.home() && !standsClear(figure, figure.target);
  };
  for (auto figure = std::ranges::find_if(figures_, noRoom); figure != figures_.end();
       figure = std::ranges::find_if(figures_, noRoom)) {
    stand(*figure, figure->home());
  }
  block();
}

void Figures::beginTick() {
  for (FigureOnMap& figure : figures_) {
    figure.drawnLast = figure.raised();
  }
}

void Figures::tick(float seconds) {
  if (!sliding()) {
    return;
  }
  const float frames = seconds / field_->rules().transition.frameSeconds;
  // The story may send one through somebody.
  const bool alongGround = std::ranges::any_of(
      figures_, [](const FigureOnMap& figure) { return figure.sliding() && !flies(figure); });
  bool landed = false;
  for (FigureOnMap& figure : figures_) {
    const bool flew = flies(figure);
    const glm::vec3 left = figure.target - figure.position;
    const float distance = glm::length(left);
    const float step = static_cast<float>(figure.figure.pace) * frames;
    figure.position = distance <= step ? figure.target : figure.position + (left * step / distance);
    landed = landed || (flew && !figure.sliding());
  }
  // The cells of one in the air stay the same until it lands.
  if (alongGround || landed) {
    block();
  }
  if (alongGround) {
    stepAside(*field_);
  }
}

const FigureOnMap* Figures::find(std::int32_t key) const {
  const auto found = std::ranges::find(figures_, key, &FigureOnMap::key);
  return found != figures_.end() ? &*found : nullptr;
}

bool Figures::sliding() const {
  return std::ranges::any_of(figures_, &FigureOnMap::sliding);
}

const FigureOnMap* Figures::faced(glm::vec3 player, float yaw) const {
  // Within a third of a turn of straight ahead.
  constexpr float LeastAhead = 0.5F;
  const glm::vec2 forward = ground(assets::forwardOfYaw(yaw));
  const FigureOnMap* best = nullptr;
  float most = LeastAhead;
  for (const FigureOnMap& figure : figures_) {
    const glm::vec2 toward = ground(figure.position - player);
    const float distance = glm::length(toward);
    const float reach = static_cast<float>(figure.figure.radius) + field_->rules().player.radius +
                        GenerousTalkAhead;
    if (figure.figure.section == 0 || distance > reach || distance <= 0.0F) {
      continue;
    }
    if (const float ahead = glm::dot(forward, toward / distance); ahead > most) {
      most = ahead;
      best = &figure;
    }
  }
  return best;
}

bool Figures::fits(const FigureOnMap& figure, glm::ivec2 point) const {
  const glm::vec3 there = worldAt(figure, point);
  return standsClear(figure, there) && clearOfCharacters(*field_, figure, there);
}

bool Figures::slideTo(std::int32_t key, glm::ivec2 point) {
  const auto figure = std::ranges::find(figures_, key, &FigureOnMap::key);
  if (figure == figures_.end() || !fits(*figure, point)) {
    return false;
  }
  figure->from = figure->position;
  figure->target = worldAt(*figure, point);
  remember(*figure);
  block();
  core::logDebug("field: figure '{}' slides to ({}, {}) on {}", figure->figure.id, point.x, point.y,
                 field_->terrain().mapId());
  return true;
}

bool Figures::put(std::int32_t key, glm::ivec2 point) {
  const auto figure = std::ranges::find(figures_, key, &FigureOnMap::key);
  if (figure == figures_.end()) {
    return false;
  }
  figure->target = worldAt(*figure, point);
  figure->position = figure->target;
  figure->drawnLast = figure->target;
  remember(*figure);
  block();
  stepAside(*field_);
  return true;
}

void Figures::sendHome() {
  for (FigureOnMap& figure : figures_) {
    figure.position = figure.home();
    figure.target = figure.position;
    figure.drawnLast = figure.position;
    remember(figure);
  }
  block();
  stepAside(*field_);
}

glm::vec3 Figures::besideFigures(glm::vec3 place) const {
  const float radius = field_->rules().player.radius;
  const auto over = std::ranges::find_if(figures_, [&](const FigureOnMap& figure) {
    return groundDistance(figure.position, place) < static_cast<float>(figure.figure.radius);
  });
  if (over == figures_.end()) {
    return place;
  }
  // A place kept up on its seat comes down.
  const glm::vec3 middle{place.x, over->position.y, place.z};
  const assets::MapCollision& collision = field_->terrain().collision();
  constexpr std::int32_t Directions = 16;
  constexpr std::int32_t MostRings = 20;
  for (std::int32_t ring = 1; ring <= MostRings; ++ring) {
    for (std::int32_t direction = 0; direction < Directions; ++direction) {
      const float angle = Turn * static_cast<float>(direction) / static_cast<float>(Directions);
      const float reach = static_cast<float>(ring) * assets::CollisionCellSize / 2.0F;
      const glm::vec3 there =
          middle + glm::vec3{std::cos(angle) * reach, 0.0F, std::sin(angle) * reach};
      if (fitsOnGrid(collision, there, radius) &&
          !collision.trigger(assets::collisionCellAt(there))) {
        return there;
      }
    }
  }
  return place;
}

bool Figures::standsClear(const FigureOnMap& figure, glm::vec3 there) const {
  const auto radius = static_cast<float>(figure.figure.radius);
  const bool offWalls =
      std::ranges::none_of(cellsUnder(there, radius), [this](assets::CollisionCell cell) {
        return field_->terrain().solid().wallAt(cell);
      });
  return offWalls && std::ranges::none_of(figures_, [&](const FigureOnMap& other) {
           return other.key != figure.key && groundDistance(other.target, there) <
                                                 radius + static_cast<float>(other.figure.radius);
         });
}

void Figures::remember(const FigureOnMap& figure) {
  if (kept_.store == nullptr) {
    return;
  }
  if (figure.target == figure.home()) {
    kept_.store->forget(kept_.map, figure.key);
  } else {
    kept_.store->put(kept_.map, figure.key, figure.point());
  }
}

void Figures::block() {
  std::vector<assets::CollisionCell> solid;
  for (const FigureOnMap& figure : figures_) {
    const auto radius = static_cast<float>(figure.figure.radius);
    // One in the air takes the place it left, not what it passes over; one that slides takes all
    // the way it has left, so nobody walks into it.
    const glm::vec3 start = flies(figure) ? figure.from : figure.position;
    const float way = flies(figure) ? 0.0F : groundDistance(start, figure.target);
    const auto parts = static_cast<std::int32_t>(std::ceil(way / assets::CollisionCellSize));
    for (std::int32_t part = 0; part < parts; ++part) {
      solid.append_range(cellsUnder(
          glm::mix(start, figure.target, static_cast<float>(part) / static_cast<float>(parts)),
          radius));
    }
    solid.append_range(cellsUnder(start, radius));
    solid.append_range(cellsUnder(figure.target, radius));
  }
  field_->terrain().solid().set(std::move(solid));
}

} // namespace dwe::game::field
