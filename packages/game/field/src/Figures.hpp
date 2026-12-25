#pragma once

#include <CoreMath.hpp>
#include <MapDocument.hpp>
#include <SceneComponents.hpp>

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace dwe::game::field {

class Field;
class FigureStore;

// A figure of the map (assets::MapFigure) where it is now, in world space.
struct FigureOnMap {
  assets::MapFigure figure;
  std::int32_t key = 0;
  glm::vec3 position{};
  // Where its slide ends; `position` while it stands.
  glm::vec3 target{};
  // Where its last slide began, and where it was drawn a tick ago.
  glm::vec3 from{};
  glm::vec3 drawnLast{};

  [[nodiscard]] bool sliding() const { return position != target; }
  [[nodiscard]] glm::vec3 home() const { return assets::toWorldPosition(figure.position); }
  // `position`, and as high over it as a hop has it now.
  [[nodiscard]] glm::vec3 raised() const;
  // Its seat (assets::MapFigure::ride, which it must have) with the figure at `at`.
  [[nodiscard]] scene::Pose seatAt(glm::vec3 at) const;
  // `target` in the original's x and z.
  [[nodiscard]] glm::ivec2 point() const;
};

// The figures of the map the field is on: solid, moved by whoever may, and put back or remembered
// when the map is entered again (assets::MapFigure::stays).
class Figures {
public:
  explicit Figures(Field& field) : field_(&field) {}

  // Where the moved ones are kept. The store must outlive the field; without one nothing stays.
  void setStore(FigureStore* store) { kept_.store = store; }
  // The figures of a map just entered, each at home or where it was left, there or on another map
  // with the same ones (assets::figuresMapOf).
  void enter(const assets::MapDocument& map);
  // Starts a tick, also the ones the field does not run on: where they are is where they were.
  void beginTick();
  // Slides the moving ones.
  void tick(float seconds);

  [[nodiscard]] std::span<const FigureOnMap> all() const { return figures_; }
  [[nodiscard]] const FigureOnMap* find(std::int32_t key) const;
  [[nodiscard]] bool sliding() const;
  // The figure with a section that a player here, facing this way, would talk to; or null.
  [[nodiscard]] const FigureOnMap* faced(glm::vec3 player, float yaw) const;
  // Whether a figure could stand on a point of the original's x and z: inside the grid, off the
  // walls and clear of the other figures and of every character.
  [[nodiscard]] bool fits(const FigureOnMap& figure, glm::ivec2 point) const;

  // Starts sliding a figure to a point, at its pace; false when there is no such figure or it does
  // not fit there, and nothing changes.
  bool slideTo(std::int32_t key, glm::ivec2 point);
  // Puts it there at once, whoever is in the way: the player and the partner step out of it.
  bool put(std::int32_t key, glm::ivec2 point);
  // Puts every figure back home at once, so a map can always be started again.
  void sendHome();
  // The spot nearest to a place where a player is not inside a figure, on the ground beside it; the
  // place itself when none is there.
  [[nodiscard]] glm::vec3 besideFigures(glm::vec3 place) const;

private:
  // Off the walls and clear of the other figures.
  [[nodiscard]] bool standsClear(const FigureOnMap& figure, glm::vec3 there) const;
  void remember(const FigureOnMap& figure);
  // Makes the cells under the figures solid, at both ends of a slide.
  void block();

  Field* field_;
  // Where the moved ones are kept, and the map they are kept under.
  struct {
    FigureStore* store = nullptr;
    std::string map;
  } kept_;
  std::vector<FigureOnMap> figures_;
};

} // namespace dwe::game::field
