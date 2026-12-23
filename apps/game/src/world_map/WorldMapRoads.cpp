#include "world_map/WorldMapRoads.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace dwe::app {

namespace {

using namespace game::world_chart;

constexpr glm::vec4 BoatInk{0.894F, 0.965F, 1.0F, 1.0F};
constexpr glm::vec4 BoatEdge{0.051F, 0.208F, 0.376F, 1.0F};
constexpr glm::vec4 BirdInk{1.0F, 1.0F, 1.0F, 1.0F};
constexpr glm::vec4 BirdEdge{0.141F, 0.251F, 0.369F, 1.0F};
constexpr glm::vec4 SeawayInk{0.941F, 0.98F, 1.0F, 0.85F};
constexpr glm::vec4 RouteEdge{0.078F, 0.094F, 0.157F, 0.85F};
constexpr glm::vec4 ShownInk{1.0F};
// A road the player knows only one end of.
constexpr float HalfKnown = 0.62F;
constexpr float RouteSpeed = 30.0F;

glm::vec4 faded(glm::vec4 color, float alpha) {
  color.a *= alpha;
  return color;
}

// How a kind of road is drawn, over the width of the roads: a thicker line of the edge's colour and
// the line itself.
struct RoadLine {
  float width = 1.0F;
  float edge = 3.6F;
  float dash = 0.0F;
  float gap = 0.0F;
  glm::vec4 ink{1.0F};
  glm::vec4 edgeInk{1.0F};
};

RoadLine lineOf(RoadKind kind, const WorldMapLook& look) {
  switch (kind) {
  case RoadKind::Boat:
    return {.width = 0.95F, .edge = 3.4F, .gap = 2.6F, .ink = BoatInk, .edgeInk = BoatEdge};
  case RoadKind::Bird:
    return {.width = 0.6F,
            .edge = 3.0F,
            .dash = 0.5F,
            .gap = 2.2F,
            .ink = BirdInk,
            .edgeInk = BirdEdge};
  case RoadKind::Mine:
  case RoadKind::Tunnel:
    return {.width = 0.95F, .dash = 1.5F, .gap = 1.9F, .ink = look.road, .edgeInk = look.roadEdge};
  default:
    return {.ink = look.road, .edgeInk = look.roadEdge};
  }
}

Box boxAround(std::span<const glm::vec2> path) {
  Box box{.min = path.front(), .max = path.front()};
  for (const glm::vec2 point : path) {
    box.include({.min = point, .max = point});
  }
  return box;
}

glm::vec2 middleOf(const std::vector<glm::vec2>& path) {
  float left = lengthOf(path) * 0.5F;
  for (std::size_t index = 1; index < path.size(); ++index) {
    const float length = glm::distance(path[index - 1], path[index]);
    if (left <= length && length > 0.0F) {
      return glm::mix(path[index - 1], path[index], left / length);
    }
    left -= length;
  }
  return path.back();
}

class Roads {
public:
  Roads(const WorldMapPicture& picture, WorldMapInk& ink)
      : picture_{picture}, view_{picture.view}, known_{picture.visit.known}, ink_{ink},
        unit_{view_.frame.screen().unit}, zoom_{view_.scale / view_.frame.homeScale()},
        shown_{std::clamp((zoom_ - 0.7F) / 0.25F, 0.0F, 1.0F)},
        closeness_{std::clamp(zoom_, 1.0F, 3.2F)} {}

  void draw() {
    if (view_.level() == Level::World) {
      drawSeaways();
    }
    if (shown_ > 0.0F) {
      drawNetwork();
    }
    if (view_.level() != Level::World) {
      drawRoute();
    }
  }

private:
  struct Seen {
    const Road* road;
    std::vector<glm::vec2> path;
    float alpha;
  };

  [[nodiscard]] std::vector<glm::vec2> onScreen(std::span<const glm::vec2> path) const {
    std::vector<glm::vec2> pixels;
    pixels.reserve(path.size());
    for (const glm::vec2 point : path) {
      pixels.push_back(view_.toScreen(point));
    }
    return pixels;
  }

  void drawSeaways() {
    for (const Land& land : picture_.visit.chart->lands) {
      ink_.stroke(onScreen(land.seaway),
                  {.width = 4.0F * unit_, .color = SeawayInk, .dash = 1.0F, .gap = 13.0F * unit_});
    }
  }

  [[nodiscard]] std::vector<Seen> roadsInView() const {
    const bool birds = picture_.filters.services.contains(Service::Bird);
    const Box visible = view_.visible();
    std::vector<Seen> seen;
    for (const Road& road : picture_.visit.chart->roads) {
      const int ends = static_cast<int>(known_.places.contains(road.from)) +
                       static_cast<int>(known_.places.contains(road.to));
      if (ends == 0 || (road.kind == RoadKind::Bird && !birds) ||
          !boxAround(road.path).overlaps(visible)) {
        continue;
      }
      seen.push_back({.road = &road,
                      .path = onScreen(road.path),
                      .alpha = shown_ * (ends == 2 ? 1.0F : HalfKnown)});
    }
    return seen;
  }

  // The edges of all of them first, so that they join where they cross.
  void drawNetwork() {
    const std::vector<Seen> seen = roadsInView();
    const float width = (3.0F + (closeness_ * 0.95F)) * unit_;
    for (const bool edge : {true, false}) {
      for (const Seen& road : seen) {
        const RoadLine line = lineOf(road.road->kind, picture_.look);
        ink_.stroke(road.path, {.width = (line.width * width) + (edge ? line.edge * unit_ : 0.0F),
                                .color = faded(edge ? line.edgeInk : line.ink, road.alpha),
                                .dash = line.dash * width,
                                .gap = line.gap * width});
      }
    }
    for (const Seen& road : seen) {
      drawMark(*road.road, road.alpha);
    }
  }

  // The little sign in the middle of a road that is not walked: a lift, a drop or a door.
  void drawMark(const Road& road, float alpha) {
    const RoadKind kind = road.kind;
    if (kind != RoadKind::Lift && kind != RoadKind::Fall && kind != RoadKind::Inside) {
      return;
    }
    const float size = (5.0F + (closeness_ * 2.0F)) * unit_;
    const glm::vec2 middle = view_.toScreen(middleOf(road.path));
    const glm::vec4 dark = faded(picture_.look.roadEdge, alpha);
    square(middle, size + (1.2F * unit_), dark);
    square(middle, size, faded(picture_.look.road, alpha));
    if (kind == RoadKind::Lift) {
      arrow(middle, {size * 0.52F, -size * 0.6F}, -size * 0.12F, dark);
      arrow(middle, {size * 0.52F, size * 0.6F}, size * 0.12F, dark);
    } else if (kind == RoadKind::Fall) {
      arrow(middle, {size * 0.6F, size * 0.7F}, 0.0F, dark);
      square(middle - glm::vec2{0.0F, size * 0.35F}, size * 0.3F, dark);
    } else {
      ink_.disc(middle - glm::vec2{0.0F, size * 0.2F}, size * 0.46F, dark);
      square(middle + glm::vec2{0.0F, size * 0.24F}, size * 0.46F, dark);
    }
  }

  void square(glm::vec2 middle, float half, glm::vec4 color) {
    const std::array corners{middle + glm::vec2{-half, -half}, middle + glm::vec2{half, -half},
                             middle + glm::vec2{half, half}, middle + glm::vec2{-half, half}};
    ink_.fill(std::array{corners[0], corners[1], corners[2], corners[0], corners[2], corners[3]},
              color);
  }

  // A triangle as wide as twice `reach.x`, from its base to `reach.y` past it.
  void arrow(glm::vec2 middle, glm::vec2 reach, float base, glm::vec4 color) {
    ink_.fill(std::array{middle + glm::vec2{-reach.x, base}, middle + glm::vec2{reach.x, base},
                         middle + glm::vec2{0.0F, base + reach.y}},
              color);
  }

  void drawRoute() {
    const std::optional<Route>& shown = picture_.selection.shown;
    const std::optional<Route>& route = shown ? shown : picture_.plan.route();
    if (!route) {
      return;
    }
    const std::vector<glm::vec2> path = onScreen(route->path);
    ink_.stroke(path, {.width = 11.0F * unit_, .color = RouteEdge});
    const float dash = 13.0F * unit_;
    const float gap = 12.0F * unit_;
    ink_.stroke(path, {.width = 5.5F * unit_,
                       .color = shown ? ShownInk : picture_.look.accent,
                       .dash = dash,
                       .gap = gap,
                       .phase = -std::fmod(picture_.seconds * RouteSpeed * unit_, dash + gap)});
  }

  const WorldMapPicture& picture_;
  const View& view_;
  const Known& known_;
  WorldMapInk& ink_;
  float unit_;
  float zoom_;
  float shown_;
  float closeness_;
};

} // namespace

void drawWorldMapRoads(const WorldMapPicture& picture, WorldMapInk& ink) {
  Roads{picture, ink}.draw();
}

} // namespace dwe::app
