#include <map/MapLayeredGrit.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>

namespace dwe::render {

namespace {

// Background pixels a second, each second.
constexpr double GritPull = 170.0;
constexpr double LongestPour = 2.5;
constexpr double ShortestPause = 10.0;
constexpr double LongestPause = 25.0;
// A stone hops once, and lies there a moment before it goes.
constexpr double HopTime = 0.28;
constexpr double LiesTime = 0.9;

// What each of the random numbers of a fall is for.
enum GritChance : std::uint32_t {
  FallStart,
  PourTime,
  GrainCount,
  GrainStart,
  GrainAcross,
  GrainAside,
  GrainSize,
  GrainPush,
  GrainTurn,
};

double timeToFall(double pixels) {
  return std::sqrt(2.0 * pixels / GritPull);
}

// One time that a crack lets something go.
class GritFall {
public:
  GritFall(const assets::MapGrit& grit, double seconds)
      : grit_{grit},
        seed_{(std::llround(grit.from.x * 8.0F) << 20) + (std::llround(grit.from.y * 8.0F) << 34)} {
    // Each starts somewhere in the first part of its turn, so that no pause is as long as the last.
    const double longest = LongestPour + timeToFall(grit.falls) + HopTime + LiesTime;
    const double loose = (LongestPause - ShortestPause) * 0.5;
    const double turn = longest + ShortestPause + loose;
    const double turns = (seconds / turn) + chanceOf(0, seed_, FallStart);
    round_ = static_cast<std::int64_t>(std::floor(turns));
    age_ = ((turns - std::floor(turns)) * turn) - (chance(0, FallStart) * loose);
  }

  [[nodiscard]] double chance(std::int64_t grain, std::uint32_t which) const {
    return chanceOf(grain, round_ + seed_, which);
  }
  [[nodiscard]] double age() const { return age_; }

  void addSand(std::vector<LayeredPoint>& points) const {
    const double pours = 1.5 + (chance(0, PourTime) * (LongestPour - 1.5));
    const int grains = 70 + static_cast<int>(chance(0, GrainCount) * 50.0);
    const double lasts = timeToFall(grit_.falls);
    for (int grain = 0; grain < grains; ++grain) {
      // Most of it goes at once, and the last grains one by one.
      const double leaves = std::pow(chance(grain, GrainStart), 1.8) * pours;
      const double age = age_ - leaves;
      if (age <= 0.0 || age >= lasts) {
        continue;
      }
      const double done = age / lasts;
      const double across = (chance(grain, GrainAcross) - 0.5) * grit_.width;
      const double aside = (chance(grain, GrainAside) - 0.5) * grit_.width * 0.8 * done;
      const double size = 0.9 + (0.6 * chance(grain, GrainSize));
      points.push_back(
          {.pixel = glm::dvec2{grit_.from} + glm::dvec2{across + aside, 0.5 * GritPull * age * age},
           .half = {size, size + (GritPull * age * 0.012)},
           // It is dust in the air before it lands.
           .opacity =
               static_cast<float>(std::min(done * 12.0, 1.0) * (1.0 - (done * done * done)))});
    }
  }

  void addPebbles(std::vector<LayeredPoint>& points) const {
    const int stones = chance(0, GrainCount) < 0.5 ? 2 : 3;
    for (int stone = 0; stone < stones; ++stone) {
      addPebble(points, stone, age_ - (0.45 * stone) - (0.3 * chance(stone, GrainStart)));
    }
  }

private:
  void addPebble(std::vector<LayeredPoint>& points, int stone, double age) const {
    const double lasts = timeToFall(grit_.falls);
    const double gone = age - lasts - HopTime;
    if (age <= 0.0 || gone >= LiesTime) {
      return;
    }
    const double push = (chance(stone, GrainPush) - 0.5) * 2.0;
    const double hop = std::clamp((age - lasts) / HopTime, 0.0, 1.0);
    const double falls = 0.5 * GritPull * std::min(age, lasts) * std::min(age, lasts);
    const double height = std::min(5.0, grit_.falls * 0.08) * 4.0 * hop * (1.0 - hop);
    const double size = 1.5 + (1.0 * chance(stone, GrainSize));
    const double rolls = (push * 2.0 * std::min(age / lasts, 1.0)) + (push * 5.0 * hop);
    points.push_back(
        {.pixel =
             glm::dvec2{grit_.from} +
             glm::dvec2{((chance(stone, GrainAcross) - 0.5) * grit_.width) + rolls, falls - height},
         .half = {size * 1.2, size * 0.9},
         .angle = static_cast<float>((chance(stone, GrainTurn) + (rolls * 0.25)) * 2.0 *
                                     std::numbers::pi),
         .opacity = static_cast<float>(1.0 - std::clamp(gone / LiesTime, 0.0, 1.0))});
  }

  const assets::MapGrit& grit_;
  std::int64_t seed_;
  std::int64_t round_ = 0;
  double age_ = 0.0;
};

// The mean colour of the rock that grit falls past, 0 to 1. The crack alone is darker than that.
glm::vec3 rockColour(const assets::Image& picture, const assets::MapGrit& grit, glm::vec2 mapSize) {
  constexpr float AroundCrack = 4.0F;
  constexpr std::size_t PixelBytes = 4;
  const glm::ivec2 size{picture.width, picture.height};
  const glm::vec2 scale = glm::vec2{size} / mapSize;
  const glm::ivec2 first =
      glm::clamp(glm::ivec2{(grit.from - AroundCrack) * scale}, glm::ivec2{0}, size - 1);
  const glm::ivec2 last =
      glm::clamp(glm::ivec2{(grit.from + glm::vec2{AroundCrack, grit.falls}) * scale},
                 glm::ivec2{0}, size - 1);
  glm::vec3 sum{0.0F};
  for (int y = first.y; y <= last.y; ++y) {
    for (int x = first.x; x <= last.x; ++x) {
      const std::size_t at =
          ((static_cast<std::size_t>(y) * picture.width) + static_cast<std::size_t>(x)) *
          PixelBytes;
      sum += glm::vec3{static_cast<float>(picture.pixels[at]),
                       static_cast<float>(picture.pixels[at + 1]),
                       static_cast<float>(picture.pixels[at + 2])};
    }
  }
  const glm::ivec2 count = last - first + 1;
  return sum / (255.0F * static_cast<float>(count.x * count.y));
}

// Fine sand is paler and lighter than the rock it was, and a stone shows its dark side: enough of
// either to be seen in front of that same rock.
glm::vec3 looseColour(assets::MapGritKind kind, glm::vec3 rock) {
  if (kind == assets::MapGritKind::Pebbles) {
    return rock * 0.45F;
  }
  const float light = glm::dot(rock, glm::vec3{0.2126F, 0.7152F, 0.0722F});
  return glm::min(glm::mix(rock, glm::vec3{light}, 0.3F) * 1.9F, glm::vec3{1.0F});
}

} // namespace

void addGrit(std::vector<LayeredPoint>& points, const assets::MapGrit& grit, double seconds) {
  const GritFall fall{grit, seconds};
  if (fall.age() <= 0.0) {
    return;
  }
  if (grit.kind == assets::MapGritKind::Sand) {
    fall.addSand(points);
  } else {
    fall.addPebbles(points);
  }
}

float wallDepth(const assets::MapGrit& grit, const assets::MapCover& cover,
                const assets::Image& image, glm::vec2 mapSize) {
  constexpr std::size_t PixelBytes = 4;
  // Of what is before the crack only the wall itself counts: a tree far in front of it hides grit.
  constexpr float WallSpan = 0.94F;
  const glm::ivec2 size{image.width, image.height};
  const float scale = static_cast<float>(size.y) / mapSize.y;
  const int x = std::clamp(static_cast<int>(grit.from.x * scale), 0, size.x - 1);
  const int first = std::clamp(static_cast<int>(grit.from.y * scale), 0, size.y - 1);
  const int last = std::clamp(static_cast<int>((grit.from.y + grit.falls) * scale), 0, size.y - 1);
  // The picture's depths are steps apart, and the grit is a step before the wall.
  const float step = (cover.far - cover.near) / 255.0F;
  float wall = MapFarClip;
  for (int y = first; y <= last; ++y) {
    const std::size_t at =
        ((static_cast<std::size_t>(y) * image.width) + static_cast<std::size_t>(x)) * PixelBytes;
    if (std::to_integer<int>(image.pixels[at + 3]) < 128) {
      continue;
    }
    const float depth =
        cover.near + (static_cast<float>(std::to_integer<int>(image.pixels[at])) * step) - step;
    if (depth < wall && (wall == MapFarClip || depth > wall * WallSpan)) {
      wall = depth;
    }
  }
  return wall;
}

void MapLayeredGrit::load(const assets::MapLayerImages& images, const MapCamera& camera) {
  release();
  mapSize_ = images.mapSize;
  const auto& hours = images.layers.hours;
  for (const assets::MapGrit& grit : images.layers.grit) {
    Crack crack{.grit = grit, .depth = MapFarClip};
    for (std::size_t hour = 0; hour < hours.size(); ++hour) {
      const auto& own = hours[hour] && hours[hour]->relight.empty() ? hours[hour] : hours.front();
      const assets::Image* picture = own ? images.find(own->picture) : nullptr;
      if (picture != nullptr) {
        crack.colours[hour] = looseColour(grit.kind, rockColour(*picture, grit, mapSize_));
      }
    }
    if (const auto floor = camera.groundAt(grit.from + glm::vec2{0.0F, grit.falls}, 0.0F)) {
      crack.depth = std::clamp(camera.viewDepth(*floor), MapNearClip, MapFarClip);
    }
    if (const auto& cover = images.layers.cover; cover) {
      if (const assets::Image* picture = images.find(cover->picture)) {
        crack.depth = std::max(std::min(crack.depth, wallDepth(grit, *cover, *picture, mapSize_)),
                               MapNearClip);
      }
    }
    cracks_.push_back(crack);
  }
}

void MapLayeredGrit::draw(DrawContext& context, const MapCamera& camera,
                          const rhi::GraphicsPipeline& pipeline, const LayeredPush& push,
                          double seconds, float shade) {
  quads_.clear();
  for (const Crack& crack : cracks_) {
    glm::vec3 colour{0.0F};
    for (std::size_t hour = 0; hour < crack.colours.size(); ++hour) {
      colour += push.weight[hour] * crack.colours[hour];
    }
    points_.clear();
    addGrit(points_, crack.grit, seconds);
    for (const LayeredPoint& point : points_) {
      addPoint(quads_, camera, point, crack.depth,
               {.place = point.pixel / mapSize_,
                .pictures = {0, 0, 0, LayerLit},
                .part = {colour, 1.0F},
                .tint = {shade, 1.0F}});
    }
  }
  quads_.draw(context, pipeline, push);
}

} // namespace dwe::render
