#pragma once

#include <RideMarks.hpp>
#include <SceneComponents.hpp>

#include <cstdint>
#include <optional>

namespace dwe::game::field {

class Field;
struct FieldInput;

// The player sitting on a figure (assets::MapFigure::ride): a direction or a click chooses one of
// the places it can go to, confirm takes it there and cancel gets off. The move itself is asked for
// as a push is (FigurePushes). The partner waits where it stands.
class FigureRide {
public:
  explicit FigureRide(Field& field) : field_(&field) {}

  // A map is entered: nobody rides.
  void clear();
  // Seats the player; false when the map has no such figure to ride, it moves or another player
  // sits on it.
  bool mount(std::int32_t figure);
  // Puts the player and the partner beside it; false when nobody rides or there is no room.
  bool dismount();
  [[nodiscard]] bool riding() const { return ridden_.has_value(); }
  // The figure under the player, or null.
  [[nodiscard]] const FigureOnMap* figure() const;
  // Where it could go now; none while it moves or something holds the field.
  [[nodiscard]] const RideMarks& marks() const { return marks_; }

  // Takes the player along with the figure; every tick, whatever holds the field.
  void carry();
  // The field while he rides; false when he does not.
  bool tick(float seconds);
  // Gives him his clip up there, unless a script has him playing another.
  void sit();

private:
  void standUp();
  void steer(const FieldInput& input, float seconds);
  // Asks for the move to the chosen place.
  void go();

  Field* field_;
  std::optional<std::int32_t> ridden_;
  RideMarks marks_;
};

} // namespace dwe::game::field
