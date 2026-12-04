#pragma once

#include "battle/screen/BattleScreen.hpp"
#include "battle_ground.hpp"
#include "boss_arrival_scene.hpp"
#include "care/feeding/FeedScene.hpp"
#include "care/field/FieldPoop.hpp"
#include "care/field/FieldToilet.hpp"
#include "dev/tools/FreeExploration.hpp"
#include "field_story_props.hpp"
#include "flow/options/NamingBox.hpp"
#include "story/scenes/StorySceneGlue.hpp"

namespace dwe::app {

struct PlayCore;

// The scenes that run on the field or instead of it: the free exploration, the battle, the story's
// scenes and props, and the partner's care scenes.
struct PlayScenes {
  explicit PlayScenes(PlayCore& core);

  FreeExploration freeExploration;
  FieldBattleGround battleGround;
  BattleScreen battleScreen;
  StorySceneGlue storyScenes;
  // The naming box the story's renaming opens, when the ruleset has the new game's scene.
  std::unique_ptr<NamingBox> namingBox;
  FeedScene feedScene;
  FieldToilet fieldToilet;
  FieldPoop fieldPoop;
  FieldStoryProps storyProps;
  BossArrivalScene bossArrival;
};

} // namespace dwe::app
