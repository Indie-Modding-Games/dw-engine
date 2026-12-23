#pragma once

#include <WorldChartView.hpp>

#include <optional>

namespace dwe::game::world_chart {

inline constexpr float FlySeconds = 0.62F;

// What moves the view. Zooming keeps the point under the cursor still, a drag goes on by inertia
// and the edges pull the view back (apps/docs/modules/game/world_chart.md «Camera»).
class Camera {
public:
  explicit Camera(const Frame& frame);

  void resize(const Screen& screen);
  void update(float seconds);

  // Multiplies the zoom, around a point of the screen; it is reached over the next frames.
  void zoomAt(float factor, glm::vec2 point);
  void grab();
  void drag(glm::vec2 pixels, float seconds);
  // `thrown` when the pointer was still moving as it let go.
  void release(bool thrown);
  // Two fingers: the point between them moved from one place to another and their gap by `factor`.
  void pinch(glm::vec2 from, glm::vec2 to, float factor);
  void pan(glm::vec2 pixels);
  // With no seconds it is there at once.
  void flyTo(glm::vec2 centre, float scale, float seconds = FlySeconds);
  // Flies to where the box fits, between two zooms.
  void fit(const Box& box, float least, float most, bool cardOpen);
  void focus(glm::vec2 point, float scale, bool cardOpen);

  [[nodiscard]] const View& view() const { return view_; }
  [[nodiscard]] bool moving() const;

private:
  struct Flight {
    glm::vec2 fromCentre;
    float fromScale;
    glm::vec2 toCentre;
    float toScale;
    float seconds;
    float passed = 0.0F;
  };

  struct Motion {
    float wantedScale = 1.0F;
    glm::vec2 anchor{0.0F};
    // Chart units per second.
    glm::vec2 speed{0.0F};
    bool held = false;
    // pan() since the last update(), and in the one before it.
    bool pushed = false;
    bool pushing = false;
  };

  void updateFlight(float seconds);
  void updateZoom(float seconds);
  void updateThrow(float seconds);

  View view_;
  Motion motion_;
  std::optional<Flight> flight_;
};

} // namespace dwe::game::world_chart
