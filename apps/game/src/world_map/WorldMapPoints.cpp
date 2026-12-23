#include "world_map/WorldMapPoints.hpp"

#include <WorldChartFill.hpp>
#include <WorldChartPoints.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace dwe::app {

namespace {

using namespace game::world_chart;

constexpr glm::vec4 Seen{1.0F};
constexpr glm::vec4 Unseen{0.553F, 0.6F, 0.671F, 1.0F};
constexpr glm::vec4 OutlineFill{1.0F, 0.965F, 0.745F, 0.16F};
constexpr glm::vec4 OutlineShade{0.078F, 0.086F, 0.118F, 0.45F};
constexpr float FilteredOut = 0.35F;
constexpr float NotSeen = 0.75F;
// How fast points swell and outlines glow, per second.
constexpr float SwellRate = 17.0F;
constexpr float GlowRate = 13.4F;
// Phone screens leave less room for points.
constexpr float CompactSize = 0.86F;

glm::vec4 faded(glm::vec4 color, float alpha) {
  color.a *= alpha;
  return color;
}

float eased(float& amount, float wanted, float rate, float seconds) {
  amount += (wanted - amount) * (1.0F - std::exp(-rate * seconds));
  return amount;
}

// What the player knows of a point.
struct Standing {
  bool seen = false;
  bool next = false;
  bool here = false;
};

Standing standingOf(const Visit& visit, Level level, std::string_view id) {
  const Known& known = visit.known;
  switch (level) {
  case Level::World:
    return {.seen = true, .next = false, .here = id == visit.hereLand()};
  case Level::Island:
    return {.seen = known.zones.contains(id),
            .next = known.nextZones.contains(id),
            .here = id == known.hereZone};
  case Level::Zone:
    break;
  }
  return {.seen = known.places.contains(id),
          .next = known.nextPlaces.contains(id),
          .here = id == known.here};
}

float sizeAt(Level level) {
  constexpr std::array Sizes{13.0F, 9.0F, 7.5F};
  return Sizes[static_cast<std::size_t>(level)];
}

// Draws one point.
class Dot {
public:
  Dot(const WorldMapPicture& picture, WorldMapInk& ink)
      : look_{picture.look}, ink_{ink}, unit_{picture.view.frame.screen().unit} {}

  // `below` for what hangs from another place, with a sign that says so.
  void body(glm::vec2 at, float radius, bool below, bool seen, float alpha) {
    const glm::vec4 color = faded(seen ? Seen : Unseen, alpha);
    ink_.disc(at, (below ? radius * 1.25F : radius) + (3.0F * unit_), faded(look_.ring, alpha));
    if (below) {
      belowSign(at, radius, color);
    } else {
      ink_.disc(at, radius, color);
    }
  }

  void ring(glm::vec2 at, float radius, float width, float alpha) {
    ink_.ring(at, radius, width * unit_, faded(look_.accent, alpha));
  }

private:
  void belowSign(glm::vec2 at, float radius, glm::vec4 color) {
    const MapStroke line{.width = 2.4F * unit_, .color = color};
    ink_.stroke(
        std::array{at + glm::vec2{-0.7F, -0.5F} * radius, at + glm::vec2{0.7F, -0.5F} * radius},
        line);
    ink_.stroke(std::array{at + glm::vec2{-0.55F, 0.02F} * radius,
                           at + glm::vec2{0.0F, 0.62F} * radius,
                           at + glm::vec2{0.55F, 0.02F} * radius},
                line);
  }

  const WorldMapLook& look_;
  WorldMapInk& ink_;
  float unit_;
};

float wantedGlow(const WorldMapPicture& picture, const Zone& zone) {
  const Selection& selection = picture.selection;
  const std::string& told = selection.told();
  switch (picture.view.level()) {
  case Level::World:
    return 0.0F;
  case Level::Island:
    if (told == zone.id || selection.chosen == zone.id) {
      return 1.0F;
    }
    return selection.zoneUnder == zone.id ? 0.4F : 0.0F;
  case Level::Zone:
    break;
  }
  const Place* place = picture.visit.chart->place(told);
  return place != nullptr && place->zone == zone.id ? 0.35F : 0.0F;
}

void drawOutline(const WorldMapPicture& picture, const Outline& outline, float alpha,
                 WorldMapInk& ink) {
  std::vector<glm::vec2> path;
  for (const glm::vec2 point : outline) {
    path.push_back(picture.view.toScreen(point));
  }
  path.push_back(path.front());
  const float unit = picture.view.frame.screen().unit;
  const glm::vec4 accent = faded(picture.look.accent, alpha);
  ink.stroke(path, {.width = 7.0F * unit, .color = faded(OutlineShade, alpha)});
  ink.stroke(path, {.width = 3.2F * unit, .color = faded(accent, 0.6F), .softness = 13.0F * unit});
  ink.stroke(path, {.width = 3.2F * unit, .color = accent});
}

void drawPoint(const WorldMapPicture& picture, const Point& point, const Standing& standing,
               float swell, WorldMapInk& ink) {
  const WorldChart& chart = *picture.visit.chart;
  const Level level = picture.view.level();
  const Screen& screen = picture.view.frame.screen();
  const float unit = screen.unit;
  const glm::vec2 at = picture.view.toScreen(point.at);
  const float radius =
      sizeAt(level) * unit * (screen.compact ? CompactSize : 1.0F) * (1.0F + (0.7F * swell));
  Dot dot{picture, ink};
  if (standing.next && !picture.filters.any()) {
    const float pulse = std::fmod((picture.seconds * 0.8F) + (point.at.x * 0.13F), 1.0F);
    dot.ring(at, radius + ((4.0F + (16.0F * pulse)) * unit), 2.6F, (1.0F - pulse) * 0.8F);
  }
  const bool passes = standing.here || picture.filters.passes(chart, picture.visit.known, point.id);
  const float alpha =
      (passes ? 1.0F : FilteredOut) * (standing.seen || standing.next ? 1.0F : NotSeen);
  const Place* place = level == Level::Zone ? chart.place(point.id) : nullptr;
  dot.body(at, radius, place != nullptr && !place->anchor.empty(), standing.seen, alpha);
  if (standing.next) {
    dot.ring(at, radius + (4.4F * unit), 3.0F, alpha);
  }
  if (swell > 0.05F) {
    dot.ring(at, radius + (7.0F * unit), 3.0F, swell);
  }
}

} // namespace

void WorldMapPoints::clear() {
  swell_.clear();
  glow_.clear();
  fills_.clear();
}

void WorldMapPoints::drawFill(const WorldMapPicture& picture, const Zone& zone, glm::vec4 color,
                              WorldMapInk& ink) {
  std::vector<glm::vec2>& fill = fills_[zone.id];
  if (fill.empty()) {
    for (const Outline& outline : zone.outlines) {
      fill.append_range(trianglesOf(outline));
    }
  }
  std::vector<glm::vec2> pixels{fill};
  std::ranges::transform(pixels, pixels.begin(),
                         [&](glm::vec2 point) { return picture.view.toScreen(point); });
  ink.fill(pixels, color);
}

void WorldMapPoints::drawOutlines(const WorldMapPicture& picture, WorldMapInk& ink) {
  for (const Zone& zone : picture.visit.chart->zones) {
    const float wanted = wantedGlow(picture, zone);
    const float glow = eased(glow_[zone.id], wanted, GlowRate, picture.frameSeconds);
    if (glow < 0.02F) {
      continue;
    }
    if (picture.view.level() == Level::Island && wanted >= 1.0F) {
      drawFill(picture, zone, faded(OutlineFill, glow), ink);
    }
    for (const Outline& outline : zone.outlines) {
      drawOutline(picture, outline, glow, ink);
    }
  }
}

// The places on the roads of the whole island, smaller than the zones.
void WorldMapPoints::drawStops(const WorldMapPicture& picture, WorldMapInk& ink) {
  const WorldChart& chart = *picture.visit.chart;
  const Known& known = picture.visit.known;
  const float unit = picture.view.frame.screen().unit;
  const float zoom = picture.view.scale / picture.view.frame.homeScale();
  const float alpha = std::clamp((zoom - 0.7F) / 0.25F, 0.0F, 1.0F);
  const float size = (4.2F + (std::clamp(zoom - 1.0F, 0.0F, 1.0F) * 2.0F)) * unit;
  Dot dot{picture, ink};
  for (const Place& place : chart.places) {
    if (chart.zone(place.zone)->mainPlace == place.id || place.id == known.here ||
        !showsPlace(known, place)) {
      continue;
    }
    const bool told = picture.selection.told() == place.id;
    const float swell =
        eased(swell_[place.id], told ? 1.0F : 0.0F, SwellRate, picture.frameSeconds);
    const float radius = size * (1.0F + (0.8F * swell));
    const glm::vec2 at = picture.view.toScreen(place.at);
    dot.body(at, radius, !place.anchor.empty(), known.places.contains(place.id), alpha);
    if (known.nextPlaces.contains(place.id)) {
      dot.ring(at, radius + (2.4F * unit), 3.0F, alpha);
    }
  }
}

void WorldMapPoints::draw(const WorldMapPicture& picture, WorldMapInk& ink) {
  const Level level = picture.view.level();
  if (level == Level::Island) {
    drawStops(picture, ink);
  }
  for (const Point& point : pointsAt(*picture.visit.chart, picture.visit.known, level)) {
    const bool told = picture.selection.pointed == point.id || picture.selection.chosen == point.id;
    const float swell =
        eased(swell_[point.id], told ? 1.0F : 0.0F, SwellRate, picture.frameSeconds);
    const Standing standing = standingOf(picture.visit, level, point.id);
    // The player's marker stands on his zone and his land.
    if (!standing.here || level == Level::Zone) {
      drawPoint(picture, point, standing, swell, ink);
    }
  }
}

} // namespace dwe::app
