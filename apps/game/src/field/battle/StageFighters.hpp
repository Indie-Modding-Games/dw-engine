#pragma once

#include <glm/vec2.hpp>

#include <cstdint>
#include <string_view>

namespace dwe::app {

struct FieldCast;
class SpeciesModels;
struct FieldCore;

// The fighters a scene puts on the field by species (a tournament's or a versus match's rival),
// drawn and animated with the field's characters until the scene clears them.
class StageFighters {
public:
  StageFighters(FieldCore& core, FieldCast& cast, SpeciesModels& speciesModels)
      : core_(core), cast_(cast), speciesModels_(speciesModels) {}
  bool addStageFighter(std::int32_t id, std::string_view species, glm::vec2 ground, float yaw);
  void clearStageFighters();

private:
  FieldCore& core_;
  FieldCast& cast_;
  SpeciesModels& speciesModels_;
};

} // namespace dwe::app
