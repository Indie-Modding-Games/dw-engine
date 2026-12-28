#include <map/MapLayeredMotion.hpp>
#include <map/MapLayeredPoints.hpp>
#include <map/MapLayeredQuads.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <numbers>

namespace dwe::render {

namespace {

constexpr double Turn = 2.0 * std::numbers::pi;
// A sway is cut fine enough for its bend to look round.
constexpr std::uint32_t SwayStrips = 10;
// How much later in its cycle the tip of a swaying piece moves than its root.
constexpr double TipDelay = 0.12;
// The wind: a slow swell that crosses the map, this many times a second and pixels long.
constexpr double GustSpeed = 0.06;
constexpr double GustLength = 1400.0;
constexpr double GustShare = 0.3;
// How long a plane takes to breathe once.
constexpr double BreathSeconds = 11.0;

// The sine of a whole number of turns less, which stays exact in a map left open for hours.
double wave(double turns) {
  return std::sin((turns - std::floor(turns)) * Turn);
}

// Two sines that never meet at the same place twice: a branch does not beat like a clock.
double windWave(const assets::MapPiece& piece, double seconds, double delay = 0.0) {
  const double turns = (seconds * piece.speed) + piece.phase - delay;
  const double gust = (1.0 - GustShare) +
                      (GustShare * wave((seconds * GustSpeed) - (piece.position.x / GustLength)));
  return gust * ((0.8 * wave(turns)) + (0.2 * wave((turns * 1.618) + piece.phase)));
}

glm::vec2 turned(glm::vec2 pixel, glm::vec2 pivot, double radians) {
  const auto sine = static_cast<float>(std::sin(radians));
  const auto cosine = static_cast<float>(std::cos(radians));
  const glm::vec2 arm = pixel - pivot;
  return pivot + glm::vec2{(arm.x * cosine) - (arm.y * sine), (arm.x * sine) + (arm.y * cosine)};
}

// From 0 at the root to 1 at the tip.
float alongPiece(const assets::MapPiece& piece, glm::vec2 pixel) {
  const auto axis = bendsAlongHeight(piece) ? 1 : 0;
  const float root = piece.pivot[axis];
  const float first = piece.position[axis];
  const float last = first + piece.size[axis];
  const float reach = std::max(std::abs(first - root), std::abs(last - root));
  return reach > 0.0F ? std::clamp(std::abs(pixel[axis] - root) / reach, 0.0F, 1.0F) : 0.0F;
}

glm::vec2 swayed(const assets::MapPiece& piece, glm::vec2 pixel, double seconds) {
  const float along = alongPiece(piece, pixel);
  const auto bend =
      static_cast<float>(windWave(piece, seconds, TipDelay * static_cast<double>(along))) * along *
      along * piece.amount.x;
  return pixel + (bendsAlongHeight(piece) ? glm::vec2{bend, 0.0F} : glm::vec2{0.0F, bend});
}

// Two pieces with the same phase do not come and go together.
std::int64_t seedOf(const assets::MapPiece& piece) {
  return std::llround((piece.position.x * 7.0F) + (piece.position.y * 4099.0F) +
                      (piece.phase * 1000.0F));
}

// Where a Turn is on its way: each round starts at another place of its area.
glm::vec2 travelled(const assets::MapPiece& piece, double seconds) {
  if (piece.amount == glm::vec2{0.0F} && piece.roam == glm::vec2{0.0F}) {
    return glm::vec2{0.0F};
  }
  const PieceRound now = roundOf(piece, seconds);
  const std::int64_t seed = seedOf(piece);
  const glm::dvec2 start{chanceOf(seed, now.round, 1) - 0.5, chanceOf(seed, now.round, 2) - 0.5};
  return (piece.roam * glm::vec2{start}) + (piece.amount * static_cast<float>(now.age));
}

} // namespace

bool bendsAlongHeight(const assets::MapPiece& piece) {
  const glm::vec2 arm = glm::abs(piece.position + (piece.size * 0.5F) - piece.pivot) / piece.size;
  return arm.y >= arm.x;
}

std::uint32_t stripsOf(const assets::MapPiece& piece) {
  return piece.move == assets::MapPieceMove::Sway ? SwayStrips : 1;
}

float reachOf(const assets::MapPiece& piece) {
  if (piece.move != assets::MapPieceMove::Swing && piece.move != assets::MapPieceMove::Spin) {
    const glm::vec2 reach = glm::abs(piece.amount) + (glm::abs(piece.roam) * 0.5F);
    return std::max(reach.x, reach.y);
  }
  const glm::vec2 last = piece.position + piece.size;
  const glm::vec2 arm =
      glm::max(glm::abs(piece.position - piece.pivot), glm::abs(last - piece.pivot));
  return glm::length(arm);
}

glm::vec2 movedPixel(const assets::MapPiece& piece, glm::vec2 pixel, double seconds) {
  switch (piece.move) {
  case assets::MapPieceMove::Swing:
    return turned(pixel, piece.pivot,
                  windWave(piece, seconds) * glm::radians(static_cast<double>(piece.amount.x)));
  case assets::MapPieceMove::Sway:
    return swayed(piece, pixel, seconds);
  case assets::MapPieceMove::Spin:
    return turned(pixel, piece.pivot, std::fmod((seconds * piece.speed) + piece.phase, 1.0) * Turn);
  case assets::MapPieceMove::Bob:
    return pixel + (piece.amount * static_cast<float>(wave((seconds * piece.speed) + piece.phase)));
  case assets::MapPieceMove::Drift:
    // There and back, slow at both ends; it starts where it was painted.
    return pixel +
           (piece.amount *
            static_cast<float>(0.5 - (0.5 * wave((seconds * piece.speed) + piece.phase + 0.25))));
  case assets::MapPieceMove::Turn:
    return pixel + travelled(piece, seconds);
  case assets::MapPieceMove::Still:
    break;
  }
  return pixel;
}

PieceRound roundOf(const assets::MapPiece& piece, double seconds) {
  if (piece.rest.y <= 0.0F) {
    const double turns = (seconds * piece.speed) + piece.phase;
    return {.round = std::llround(std::floor(turns)), .age = turns - std::floor(turns)};
  }
  // A round and its rest take the same time each; the round starts somewhere in the slack.
  const glm::dvec2 rest{piece.rest};
  const double slack = (rest.y - rest.x) * 0.5;
  const double whole = (1.0 / piece.speed) + rest.x + slack;
  const double turns = (seconds / whole) + piece.phase;
  const std::int64_t round = std::llround(std::floor(turns));
  const double passed = (turns - std::floor(turns)) * whole;
  const double age = (passed - (slack * chanceOf(seedOf(piece), round, 0))) * piece.speed;
  return {.round = round, .age = age < 1.0 ? age : -1.0};
}

float presenceOf(const assets::MapPiece& piece, const assets::PerHour<float>& hours, double seconds,
                 bool living) {
  const bool always = std::ranges::all_of(piece.hours, std::identity{});
  const bool rests = piece.rest.y > 0.0F;
  if (!living && (rests || (!always && piece.move != assets::MapPieceMove::Still))) {
    return 0.0F;
  }
  if (rests && roundOf(piece, seconds).age < 0.0) {
    return 0.0F;
  }
  if (always) {
    return 1.0F;
  }
  assets::PerHour<float> shown{};
  for (std::size_t hour = 0; hour < shown.size(); ++hour) {
    shown[hour] = piece.hours[hour] ? 1.0F : 0.0F;
  }
  return mixed(shown, hours);
}

TurnFrame turnFrame(const assets::MapPiece& piece, double seconds) {
  if (piece.move != assets::MapPieceMove::Turn || piece.frames < 2) {
    return {};
  }
  const double at = std::max(roundOf(piece, seconds).age, 0.0) * piece.frames;
  const std::int32_t frame = std::min(static_cast<std::int32_t>(at), piece.frames - 1);
  return {.frame = frame,
          .next = (frame + 1) % piece.frames,
          .nextOpacity = static_cast<float>(at - frame)};
}

TurnFrame facingFrame(const assets::MapPiece& piece, double turns) {
  const auto nearest =
      static_cast<std::int32_t>(std::lround((turns - std::floor(turns)) * piece.frames));
  return {.frame = nearest % piece.frames};
}

float lampLevel(const assets::MapLampLight& light, std::size_t lamp, double seconds) {
  const double turns = (seconds * light.speed) + (0.37 * static_cast<double>(lamp));
  const double stray =
      (0.5 * wave(turns)) + (0.3 * wave(turns * 2.31)) + (0.2 * wave(turns * 5.17));
  return 1.0F + (light.flicker * static_cast<float>(stray));
}

bool comesInTheEvening(const assets::MapLampLight& light) {
  constexpr float Stronger = 1.1F;
  return light.strength[assets::NightHour] >= Stronger * light.strength[assets::DayHour];
}

float lampChange(const assets::MapLampLight& light, float level, float strength) {
  return (light.apart ? level : level - 1.0F) * strength;
}

EveningLamp eveningLamp(const assets::MapLampLight& light, float level, float strength) {
  // The glass of a lamp that is out still takes some of the hour's light.
  constexpr float Glass = 0.4F;
  const float full = level * std::ranges::max(light.strength);
  return light.apart
             ? EveningLamp{.out = 0.0F, .lit = full}
             : EveningLamp{.out = (Glass - 1.0F) * strength, .lit = full - (Glass * strength)};
}

bool foreignToLamps(const assets::MapPiece& piece, std::span<const assets::MapLampLight> lights) {
  return (piece.tie.object || piece.tie.after) &&
         std::ranges::none_of(lights, &assets::MapLampLight::apart);
}

float breathOf(const assets::MapPlane& plane, double seconds) {
  return 1.0F -
         (plane.breathe * static_cast<float>(0.5 + (0.5 * wave((seconds / BreathSeconds) - 0.25))));
}

glm::vec2 driftOf(const assets::MapPlane& plane, glm::vec2 planeSize, glm::vec2 mapSize,
                  double seconds) {
  const glm::dvec2 round = plane.repeat ? glm::dvec2{planeSize.x, planeSize.y + mapSize.y}
                                        : glm::dvec2{planeSize + mapSize};
  const glm::dvec2 half = round * 0.5;
  return glm::mod((glm::dvec2{plane.drift} * seconds) + half, round) - half;
}

glm::vec4 readPart(const assets::MapPlane& plane) {
  const float beside = plane.repeat ? 1.0e6F : 0.0F;
  return {-beside, 0.0F, 1.0F + beside, 1.0F};
}

float rowWidth(const assets::MapPlane& plane, float top, float height, float y) {
  if (!plane.horizon) {
    return 1.0F;
  }
  const float first = top - *plane.horizon;
  const float last = first + height;
  return (y - *plane.horizon) / (std::abs(first) > std::abs(last) ? first : last);
}

} // namespace dwe::render
