#pragma once

#include <dwe/assets/virtual_file_system.hpp>

#include <memory>
#include <string_view>
#include <vector>

#include "field/actors/FieldActor.hpp"
#include "field/actors/SpriteCharacters.hpp"

namespace dwe::app {

class ActorPoses;
struct FieldCore;
class SpeciesModels;
class TimeOfDayLight;

// field/sprite_characters of the game pack (parseSpriteCharacters); none, with a warning, when it
// is missing or wrong.
SpriteCharacterTable loadSpriteCharacters(const assets::VirtualFileSystem& files);
struct StandIn {
  SpriteCharacter character;
  std::unique_ptr<FieldActor> actor;
};

class SpriteStandIns {
public:
  SpriteStandIns(FieldCore& core, SpeciesModels& speciesModels, ActorPoses& actorPoses,
                 TimeOfDayLight& timeOfDayLight)
      : core_(core), speciesModels_(speciesModels), actorPoses_(actorPoses),
        timeOfDayLight_(timeOfDayLight) {}
  // 3D characters (sprite_characters.hpp): the characters some maps draw as sprites drawn as their
  // species' models, or as the original's sprites. Only the look changes.
  void loadTable();
  void setModelCharacters(bool on);
  [[nodiscard]] bool modelCharacters() const { return modelCharacters_; }
  // The models standing in for the map's sprite characters:
  // loaded on entering a map with the setting on, drawn while their sprites would show.
  void standInSpriteCharacters(std::string_view mapId);
  void drawSpriteCharacters(double animationSeconds);

private:
  FieldCore& core_;
  SpeciesModels& speciesModels_;
  ActorPoses& actorPoses_;
  TimeOfDayLight& timeOfDayLight_;
  // field/sprite_characters, and the models standing in for the map's (one per character, none for
  // a species whose model could not load).
  SpriteCharacterTable spriteCharacterTable_;
  std::vector<StandIn> standIns_;
  bool modelCharacters_ = true;
};

} // namespace dwe::app
