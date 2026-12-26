#include "world_map/WorldMapMarks.hpp"

#include <WorldChartFilters.hpp>
#include <WorldChartPoints.hpp>

#include <algorithm>
#include <optional>
#include <span>
#include <utility>

#include "world_map/WorldMapPlates.hpp"
#include "world_map/WorldMapSpots.hpp"
#include "world_map/WorldMapTold.hpp"

namespace dwe::app {

using game::world_chart::Box;
using game::world_chart::Label;
using game::world_chart::Level;
using game::world_chart::Point;
using game::world_chart::Service;
using game::world_chart::View;
using game::world_chart::Visit;
using screens::listEntryName;
using screens::ScreenSettings;

namespace {

// In pixels of a 1920 x 1080 screen: how far from its point each badge and plate goes.
constexpr float BadgeOver = 32.0F;
constexpr float BadgeUnder = 22.0F;
constexpr float BadgeGap = 34.0F;
// What is this far off the screen is left out.
constexpr float Margin = 160.0F;

constexpr std::size_t MostFound = 3;
constexpr std::size_t MostServices = 5;
// The zoom, over the island's, from which every service of a place shows.
constexpr float ServicesFrom = 2.15F;

class MarksWriter {
public:
  explicit MarksWriter(const WorldMapScene& scene)
      : scene_{scene}, visit_{scene.tour.visit()}, view_{scene.tour.browser().view()},
        told_{scene.tour.browser().selection().told()} {}

  void addNames(const std::vector<Label>& labels, const std::optional<Box>& told) {
    std::size_t row = 0;
    const Box sight = worldMapSight(scene_);
    const std::vector<Box> covers = worldMapCovers(scene_);
    const auto add = [&](const Label& label) {
      const glm::vec2 at = worldMapPixel(scene_, label.at) + label.offset;
      const Box box = boxOf(at, label);
      if ((told && (label.id == told_ || told->overlaps(box))) || !readsWhole(box, sight, covers)) {
        return;
      }
      const auto entry = [&](std::string_view field, ui::UiValue value) {
        put(listEntryName("world_map.label", row, field), std::move(value));
      };
      const auto& filters = scene_.tour.notes().filters;
      entry("name", worldMapNameKey(*visit_.chart, label.id));
      entry("zone", label.zone);
      entry("x", static_cast<double>(at.x));
      entry("y", static_cast<double>(at.y));
      entry("size", static_cast<double>(label.size));
      entry("dim", !filters.passes(*visit_.chart, visit_.known, label.id));
      ++row;
    };
    std::ranges::for_each(labels, add);
    put("world_map.labels", static_cast<double>(row));
  }

  void addBadges() {
    std::size_t row = 0;
    for (const Point& point : pointsAt(*visit_.chart, visit_.known, view_.level())) {
      const auto& [services, found] = servicesToMark(point);
      const bool here = point.id == worldMapHereId(scene_);
      const float unit = view_.frame.screen().unit;
      const glm::vec2 middle = worldMapPixel(scene_, point.at) +
                               glm::vec2{0.0F, (here ? BadgeUnder : -BadgeOver) * unit};
      if (!onScreen(middle)) {
        continue;
      }
      for (std::size_t i = 0; i < services.size(); ++i, ++row) {
        const float aside =
            static_cast<float>(i) - (static_cast<float>(services.size() - 1) * 0.5F);
        put(listEntryName("world_map.badge", row, "service"), std::string{nameOf(services[i])});
        put(listEntryName("world_map.badge", row, "x"),
            static_cast<double>(middle.x + (aside * BadgeGap * unit)));
        put(listEntryName("world_map.badge", row, "y"), static_cast<double>(middle.y));
        put(listEntryName("world_map.badge", row, "found"), found);
      }
    }
    put("world_map.badges", static_cast<double>(row));
  }

  void addPlayers(const std::optional<glm::vec2>& plate) {
    put("world_map.partner", scene_.partner);
    put("world_map.me_key", worldMapNameKey(*visit_.chart, worldMapHereId(scene_)));
    put("world_map.me_full", scene_.seconds < WorldMapPlateSeconds);
    putAt("world_map.me", worldMapPixel(scene_, worldMapSpot(scene_)));
    put("world_map.me_plate", plate.has_value());
    if (plate) {
      putAt("world_map.me_plate", *plate);
    }
    for (std::size_t row = 0; row < scene_.friends.players().size(); ++row) {
      const auto& spot = scene_.friends.spot(row);
      const bool shown = spot.has_value() && view_.level() != Level::World;
      put(listEntryName("world_map.player", row, "shown"), shown);
      put(listEntryName("world_map.player", row, "picked"), scene_.friends.picked() == row);
      if (shown) {
        const glm::vec2 at = worldMapPixel(scene_, *spot);
        put(listEntryName("world_map.player", row, "left"), static_cast<double>(at.x));
        put(listEntryName("world_map.player", row, "top"), static_cast<double>(at.y));
      }
    }
  }

  void addGoal() {
    const auto* goal = visit_.chart->place(scene_.tour.notes().plan.goal());
    const bool shown = goal != nullptr && view_.level() != Level::World;
    put("world_map.goal", shown);
    if (shown) {
      putAt("world_map.goal", worldMapPixel(scene_, goal->at));
    }
  }

  void addPlate(const std::optional<Box>& plate) {
    put("world_map.plate", plate.has_value());
    if (plate) {
      putAt("world_map.plate", plate->min);
      addTold(out_, "world_map.plate", worldMapTold(visit_, told_));
    }
  }

  ScreenSettings take() { return std::move(out_); }

private:
  struct Marked {
    std::vector<Service> services;
    bool found = false;
  };

  void put(std::string name, ui::UiValue value) {
    out_.push_back({.name = std::move(name), .value = std::move(value)});
  }

  void putAt(std::string_view name, glm::vec2 at) {
    put(std::string{name} + "_x", static_cast<double>(at.x));
    put(std::string{name} + "_y", static_cast<double>(at.y));
  }

  [[nodiscard]] bool onScreen(glm::vec2 fromCorner) const {
    const glm::vec2 pixel = fromCorner + view_.toScreen(glm::vec2{0.0F});
    const glm::vec2 margin{Margin * view_.frame.screen().unit};
    return Box{.min = -margin, .max = view_.frame.screen().size + margin}.contains(pixel);
  }

  [[nodiscard]] Box boxOf(glm::vec2 middle, const Label& label) const {
    const auto text = scene_.writing.texts.find(label.id);
    const float width = text != scene_.writing.texts.end() ? text->second.width : 0.0F;
    const glm::vec2 half = glm::vec2{width, 1.0F} * (label.size * 0.5F);
    return {.min = middle - half, .max = middle + half};
  }

  // A name half hidden by a panel or by the edge of the screen reads worse than none.
  [[nodiscard]] static bool readsWhole(const Box& box, const Box& sight,
                                       std::span<const Box> covers) {
    return sight.contains(box.min) && sight.contains(box.max) &&
           std::ranges::none_of(covers, [&](const Box& cover) { return cover.overlaps(box); });
  }

  [[nodiscard]] Marked servicesToMark(const Point& point) const {
    const auto& filters = scene_.tour.notes().filters;
    if (filters.any()) {
      Marked marked{.services = filters.found(*visit_.chart, visit_.known, point.id),
                    .found = true};
      marked.services.resize(std::min(marked.services.size(), MostFound));
      return marked;
    }
    if (view_.level() != Level::Zone || view_.scale < view_.frame.homeScale() * ServicesFrom) {
      return {};
    }
    Marked marked{.services = knownServices(*visit_.chart, visit_.known, point.id)};
    marked.services.resize(std::min(marked.services.size(), MostServices));
    return marked;
  }

  const WorldMapScene& scene_;
  const Visit& visit_;
  const View& view_;
  std::string told_;
  ScreenSettings out_;
};

} // namespace

ScreenSettings WorldMapMarks::settings(const WorldMapScene& scene) {
  MarksWriter writer{scene};
  const WorldMapPlates plates = worldMapPlates(scene);
  writer.addNames(labels_.place(scene, plates.own), plates.told);
  writer.addBadges();
  writer.addPlayers(plates.own);
  writer.addGoal();
  writer.addPlate(plates.told);
  return writer.take();
}

} // namespace dwe::app
