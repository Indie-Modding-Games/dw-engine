#pragma once

#include <FieldExtraToilets.hpp>

#include <glm/mat4x4.hpp>

#include <map>
#include <string>
#include <vector>

namespace dwe::assets {
struct ModelData;
} // namespace dwe::assets

namespace dwe::app {

struct FieldActor;
struct FieldCast;
struct FieldCore;
struct SpeciesModelsState;
class FieldProps;

// Draws the booths of the current map's extra toilets while they are on (game::field::ExtraToilet),
// and gives them the size of the biggest partner on the map: this player's and, in a co-op game,
// the others'.
class ToiletBooths {
public:
  ToiletBooths(FieldCore& core, FieldCast& cast, const SpeciesModelsState& species,
               FieldProps& props)
      : core_(core), cast_(cast), species_(species), props_(props) {}

  // Draws the ones of this map in the size they must have, without growing; call it after each map
  // entry and after the option changes.
  void show();
  // Follows the partners' size; call it after each tick.
  void follow();
  // Moves on the booths that change size; call it before each frame.
  void advance(double seconds);

private:
  // A booth on its way from the size and place it had.
  struct Growth {
    float side = 0.0F;
    glm::vec3 place{0.0F};
    double seconds = 0.0;
  };

  [[nodiscard]] game::field::PartnerRoom room();
  [[nodiscard]] game::field::PartnerRoom roomOf(const FieldActor& actor, float scale);
  [[nodiscard]] std::vector<glm::vec3> standing() const;
  void draw();

  FieldCore& core_;
  FieldCast& cast_;
  const SpeciesModelsState& species_;
  FieldProps& props_;
  // The room each model takes at scale 1, by the model's id.
  std::map<std::string, game::field::PartnerRoom> rooms_;
  std::vector<Growth> growths_;
  // The models drawn last.
  std::vector<std::string> shown_;
};

} // namespace dwe::app
