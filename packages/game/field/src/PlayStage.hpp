#pragma once

#include <FieldBodies.hpp>
#include <FieldHolds.hpp>
#include <FigurePushes.hpp>
#include <FigureRide.hpp>
#include <FigureRiders.hpp>
#include <Figures.hpp>
#include <MapObjects.hpp>
#include <ScriptActors.hpp>
#include <StageCamera.hpp>

namespace dwe::game::field {

class Field;

// What holds the field's play for a while: the scripts, the care scenes and the item notices, with
// the camera, the objects and the figures they move.
class PlayStage {
public:
  PlayStage(Field& field, const FieldBodies& bodies)
      : camera_(bodies), script_(bodies), holds_(field, bodies), figures_(field), pushes_(field),
        ride_(field), riders_(field) {}

  [[nodiscard]] auto& camera(this auto& self) { return self.camera_; }
  [[nodiscard]] auto& objects(this auto& self) { return self.objects_; }
  // The solid things with a model that stand on the map.
  [[nodiscard]] auto& figures(this auto& self) { return self.figures_; }
  // The player pushing them.
  [[nodiscard]] auto& pushes(this auto& self) { return self.pushes_; }
  // The player sitting on one of them.
  [[nodiscard]] auto& ride(this auto& self) { return self.ride_; }
  // The other players of a shared game who do.
  [[nodiscard]] auto& riders(this auto& self) { return self.riders_; }
  [[nodiscard]] auto& script(this auto& self) { return self.script_; }
  [[nodiscard]] auto& holds(this auto& self) { return self.holds_; }

private:
  StageCamera camera_;
  MapObjects objects_;
  ScriptActors script_;
  FieldHolds holds_;
  Figures figures_;
  FigurePushes pushes_;
  FigureRide ride_;
  FigureRiders riders_;
};

} // namespace dwe::game::field
