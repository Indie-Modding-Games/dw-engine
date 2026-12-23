#pragma once

#include <WorldChartCamera.hpp>
#include <WorldChartPlan.hpp>

#include <optional>
#include <string>
#include <string_view>

namespace dwe::game::world_chart {

// What the player points at and what he has chosen: ids of lands, zones or places, empty for none.
struct Selection {
  std::string pointed;
  std::string chosen;
  // A zone under the pointer, with no point of it near.
  std::string zoneUnder;
  // The way to an exit he asked to see.
  std::optional<Route> shown;
  // Whether he moves with keys or a pad, which always keep something pointed at.
  bool byKeys = false;

  // What the map tells about: the pointed, else the chosen.
  [[nodiscard]] const std::string& told() const { return pointed.empty() ? chosen : pointed; }
};

// How close the player's own spot is seen when going to it, over the home scale.
inline constexpr float HomeZoom = 2.6F;

// Going over the map: what a click, a key or a button does to the camera and the selection
// (apps/docs/modules/game/world_chart.md «Going over the map»). The visit must outlive it.
class Browser {
public:
  Browser(const Visit& visit, const Frame& frame);

  [[nodiscard]] auto& camera(this auto& self) { return self.camera_; }
  [[nodiscard]] const View& view() const { return camera_.view(); }
  [[nodiscard]] const Selection& selection() const { return selection_; }

  // The pointer over a pixel, choosing what is `reach` pixels around it; nothing with no pixel.
  void point(std::optional<glm::vec2> pixel, float reach);
  // What a press at a pixel means: a point, or the player's own mark.
  [[nodiscard]] std::string under(glm::vec2 pixel, float reach) const;
  // Opens the card of a point.
  void choose(std::string_view id);
  // Goes into a land or a zone, or opens a place's card up close.
  void enter(std::string_view id);
  void enterLevel(Level level);
  // Closes the card or goes up a level; false when there is nothing left to go back from.
  bool back();
  // To the player.
  void goHome();
  // To the next point in a direction, from the keys or the stick.
  void step(glm::vec2 direction);
  // Chooses a point of any level and goes to where it shows.
  void find(std::string_view id);
  void showWay(const Route& route);
  // The zone of the place in hand, or else the one the view is over.
  [[nodiscard]] std::string zoneInView() const;

private:
  void goToLand(std::string_view id);
  void keepInView(glm::vec2 point);

  const Visit* visit_;
  Camera camera_;
  Selection selection_;
};

} // namespace dwe::game::world_chart
