#include <WorldChartLabels.hpp>

#include <algorithm>
#include <limits>
#include <optional>
#include <span>

#include "labels/LabelGround.hpp"

namespace dwe::game::world_chart {

namespace {

// Sizes in pixels of a 1920 x 1080 screen.
constexpr float ZoneSize = 22.0F;
constexpr float PlaceSize = 18.0F;
constexpr float PlaceSizeNear = 22.0F;
constexpr float CompactSize = 0.92F;
constexpr float HalfHeight = 0.62F;
constexpr float SideMargin = 4.0F;
constexpr float PointGap = 5.0F;
constexpr float ZonePoint = 11.0F;
constexpr float PlacePoint = 7.0F;
constexpr float PlacePointNear = 10.0F;
// Two points with the same name this close share one.
constexpr float SameNameGap = 520.0F;

// The places' names show from this part of the home scale on.
constexpr float PlaceNamesFrom = 1.35F;
// What each spot costs over the one before it, in the ground's price.
constexpr float LaterSpot = 0.3F;
// A name is closer to its own point than to any other by at least this much.
constexpr float OwnPointLead = 1.15F;
// The ground a zone's landmark takes over its spot, in units.
constexpr glm::vec2 LandmarkHalf{2.4F, 4.2F};

struct Candidate {
  std::string id;
  const LabelText* text;
  glm::vec2 at;
  float size;
  float point;
  float rank;
  bool zone;
};

float gapTo(const Box& box, glm::vec2 point) {
  return glm::length(glm::max(glm::max(box.min - point, point - box.max), glm::vec2{0.0F}));
}

Box around(glm::vec2 middle, glm::vec2 half) {
  return {.min = middle - half, .max = middle + half};
}

const LabelText* textOf(const LabelScene& scene, std::string_view id) {
  const auto found = scene.texts.find(id);
  return found == scene.texts.end() || found->second.text.empty() ? nullptr : &found->second;
}

std::size_t mapsIn(const WorldChart& chart, std::string_view zone) {
  return static_cast<std::size_t>(std::ranges::count_if(chart.maps, [&](const auto& entry) {
    return chart.place(entry.second.place)->zone == zone;
  }));
}

class Placer {
public:
  explicit Placer(const LabelScene& scene)
      : scene_{scene}, scale_{scene.view.scale}, unit_{scene.view.frame.screen().unit},
        island_{scene.view.level() == Level::Island}, ground_{scene} {}

  std::vector<Label> place() {
    std::vector<Candidate> candidates = this->candidates();
    std::ranges::stable_sort(candidates, std::ranges::greater{}, &Candidate::rank);
    std::vector<Label> labels;
    for (const Candidate& candidate : candidates) {
      if (repeated(candidate, labels)) {
        continue;
      }
      if (const auto offset = spotFor(candidate)) {
        labels.push_back({.id = candidate.id,
                          .zone = candidate.zone,
                          .at = candidate.at,
                          .offset = *offset,
                          .size = candidate.size});
      }
    }
    return labels;
  }

private:
  [[nodiscard]] float sized(float size) const {
    const float compact = scene_.view.frame.screen().compact ? CompactSize : 1.0F;
    return size * unit_ * scene_.textSize * compact;
  }

  [[nodiscard]] bool standsForZone(const Place& place) const {
    return scene_.chart.zone(place.zone)->mainPlace == place.id;
  }

  void addZones(std::vector<Candidate>& candidates) const {
    for (const Zone& zone : scene_.chart.zones) {
      const LabelText* text = textOf(scene_, zone.id);
      if (text != nullptr && scene_.known.zones.contains(zone.id) &&
          zone.id != scene_.known.hereZone) {
        candidates.push_back(
            {.id = zone.id,
             .text = text,
             .at = zone.at,
             .size = sized(ZoneSize),
             .point = ZonePoint,
             .rank = 50.0F + (2.0F * static_cast<float>(mapsIn(scene_.chart, zone.id))),
             .zone = true});
      }
    }
  }

  void addPlaces(std::vector<Candidate>& candidates) const {
    for (const Place& place : scene_.chart.places) {
      const LabelText* text = textOf(scene_, place.id);
      const bool named = island_ && standsForZone(place);
      if (text != nullptr && scene_.known.places.contains(place.id) && !named &&
          place.id != scene_.known.here) {
        candidates.push_back({.id = place.id,
                              .text = text,
                              .at = place.at,
                              .size = sized(island_ ? PlaceSize : PlaceSizeNear),
                              .point = island_ ? PlacePoint : PlacePointNear,
                              .rank = 10.0F + (3.0F * static_cast<float>(place.services.size())),
                              .zone = false});
      }
    }
  }

  [[nodiscard]] std::vector<Candidate> candidates() const {
    std::vector<Candidate> found;
    if (scene_.view.level() == Level::World) {
      return found;
    }
    if (island_) {
      addZones(found);
    }
    if (scale_ > scene_.view.frame.homeScale() * PlaceNamesFrom) {
      addPlaces(found);
    }
    return found;
  }

  [[nodiscard]] bool repeated(const Candidate& candidate, std::span<const Label> labels) const {
    return std::ranges::any_of(labels, [&](const Label& label) {
      return textOf(scene_, label.id)->text == candidate.text->text &&
             (island_ || glm::distance(label.at, candidate.at) * scale_ < SameNameGap * unit_);
    });
  }

  // Whether another point of the same sort would claim the name, or its landmark is under it.
  template <typename Item>
  [[nodiscard]] bool claimed(const Box& box, const Candidate& candidate,
                             const std::vector<Item>& items, const Names& known) const {
    const float own = gapTo(box, candidate.at * scale_) * OwnPointLead;
    return std::ranges::any_of(items, [&](const Item& item) {
      if (item.id == candidate.id || !known.contains(item.id)) {
        return false;
      }
      const Box landmark{.min = (item.at - LandmarkHalf) * scale_,
                         .max = (item.at + glm::vec2{LandmarkHalf.x, 0.0F}) * scale_};
      return gapTo(box, item.at * scale_) <= own || (island_ && box.overlaps(landmark));
    });
  }

  [[nodiscard]] bool isClaimed(const Box& box, const Candidate& candidate) const {
    if (island_) {
      return candidate.zone && claimed(box, candidate, scene_.chart.zones, scene_.known.zones);
    }
    return claimed(box, candidate, scene_.chart.places, scene_.known.places);
  }

  // Under and over the point first, then its sides, its corners and further away.
  static std::vector<glm::vec2> spots(const Candidate& candidate, glm::vec2 half, float gap) {
    const float x = gap + half.x;
    const float y = gap + half.y;
    const float corner = gap + (half.x * 0.8F);
    std::vector<glm::vec2> spots{{0, y},
                                 {0, -y},
                                 {x, 0},
                                 {-x, 0},
                                 {corner, -y},
                                 {-corner, -y},
                                 {corner, y},
                                 {-corner, y},
                                 {0, gap + (half.y * 2.4F)},
                                 {0, -gap - (half.y * 2.4F)}};
    if (candidate.zone) {
      for (const float part : {0.35F, -0.35F, 0.65F, -0.65F}) {
        spots.emplace_back(half.x * part, y);
        spots.emplace_back(half.x * part, -y);
      }
      for (const float part : {0.0F, 0.5F, -0.5F}) {
        spots.emplace_back(half.x * part, gap + (half.y * 3.6F));
        spots.emplace_back(half.x * part, -gap - (half.y * 3.6F));
      }
    }
    return spots;
  }

  // The spot with the least under it; between two alike, the first one.
  std::optional<glm::vec2> spotFor(const Candidate& candidate) {
    const glm::vec2 half{(candidate.text->width * candidate.size * 0.5F) + (SideMargin * unit_),
                         candidate.size * HalfHeight};
    std::optional<glm::vec2> best;
    float least = std::numeric_limits<float>::max();
    float order = 0.0F;
    for (const glm::vec2 offset : spots(candidate, half, (candidate.point + PointGap) * unit_)) {
      const Box box = around((candidate.at * scale_) + offset, half);
      const auto price = ground_.price(box, candidate.zone);
      const float whole = price.value_or(0.0F) + (order++ * LaterSpot);
      if (price && whole < least && !isClaimed(box, candidate)) {
        least = whole;
        best = offset;
      }
    }
    if (best) {
      ground_.take(around((candidate.at * scale_) + *best, half));
    }
    return best;
  }

  const LabelScene& scene_;
  float scale_;
  float unit_;
  bool island_;
  LabelGround ground_;
};

} // namespace

std::vector<Label> placeLabels(const LabelScene& scene) {
  return Placer{scene}.place();
}

} // namespace dwe::game::world_chart
