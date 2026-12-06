#pragma once

#include <DigimonTable.hpp>
#include <PartnerRoutines.hpp>
#include <ScreenHistory.hpp>
#include <SessionStoryLua.hpp>
#include <SessionStoryProps.hpp>
#include <StoryBattle.hpp>
#include <StoryPorts.hpp>
#include <StoryRoutines.hpp>
#include <StoryScenes.hpp>

#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::story {
class StoryRunner;
} // namespace dwe::game::story

namespace dwe::session {

class GameSession;

// The save section of the previous screen (main_menu.c: writeSavegame keeps CURRENT_SCREEN,
// CURRENT_EXIT, PREVIOUS_SCREEN and PREVIOUS_EXIT; main.c puts them back on a load).
inline constexpr std::string_view ScreensSaveName = "screens";

// The story systems the scenes build once the story's VM is there, and publish in it.
struct StoryScenePorts {
  // The save section of the screens (StoryScenes::addSaveSections).
  std::unique_ptr<game::save::SectionSerializer> screensSave;
  std::unique_ptr<game::story::StoryBattlePort> battlePort;
  std::unique_ptr<game::story::PartnerScenePort> partnerPort;
  std::unique_ptr<game::story::StoryBattles> battles;
  std::unique_ptr<game::story::PartnerRoutines> partner;
  std::unique_ptr<StoryPropOrders> propOrders;
  // Whether the orders are published in the story's VM.
  bool published = false;
};

// What the scenes keep of the field between frames, as the original keeps it.
struct StorySceneMarks {
  // The dirt pile's size (map_object.c: DIRT_PILE_SIZE_COUNTER), which nothing resets, and the
  // boulder (MAP_3D_OBJ[0]); story_props.hpp.
  std::int32_t dirtPileSize = DirtPileFullSize;
  BoulderShown boulder;
  // The Angemon shrine's pedestal (map_object.c: ANGEMON_PEDESTAL_PROGRESS_X/_Z).
  AngemonPedestalShown pedestal;
  // The mist's palettes (overworld.c: MIST_CLUT_Y), which nothing resets.
  MistPalettes mist;
  // The map routine 51 or 52 put its sound bank in slot 8 on, until the field leaves it.
  std::optional<std::string> routineSoundsMap;
  // The recruit triggers as last seen, to tell a new resident.
  std::vector<bool> recruits;
};

// The partner's death as the scenes follow it (rules.death).
struct StoryDeathState {
  // A lost life or a death whose section has not run yet.
  bool deathPending = false;
  // A rebirth with no lives left that waits for the egg box first (life.rebirth's
  // random_egg_without_lives off, the option choose_egg_after_lives_lost).
  bool rebirthAfterEggBox = false;
  // A death whose section started its scene: the partner stays dead until the rebirth's scene.
  bool dying = false;
};

// What the story's battles, scenes and routines share: the rules, the queues the app takes, and the
// state the original keeps for them. The routines' files (story_routines/) work on it.
struct StoryScenesContext {
  explicit StoryScenesContext(StoryScenesDesc d) : desc{d} {}

  [[nodiscard]] game::story::StoryStatePort& state() const;
  [[nodiscard]] game::story::StoryRunner& runner() const;
  // The operand variable's value (pstat 254); 0, logged, when it cannot be read.
  [[nodiscard]] std::int64_t operand() const;
  [[nodiscard]] std::int64_t variable(std::int64_t variable) const;
  [[nodiscard]] bool trigger(std::int64_t trigger) const;

  StoryScenesDesc desc;
  StoryScenesRules rules;
  StorySceneSetup setup;
  std::optional<assets::DigimonTable> digimon;
  GameSession* session = nullptr;
  // Whether the ruleset has the section.
  bool enabled = false;
  game::story::ScreenHistory screens;
  game::story::SceneSync sync;
  game::story::RoutineTable routines;
  StoryScenePorts ports;
  // The app's queues.
  StorySceneRequests requests;
  StorySceneMarks marks;
  StoryDeathState death;
};

// The routines of the opening (story_routines/*.cpp), one file each; each registers its own.
core::Result<void> registerOpeningRoutines(StoryScenesContext& scenes);

// The props' orders on the context's state and queue (story_props.cpp).
std::unique_ptr<StoryPropOrders> makePropOrders(StoryScenesContext& scenes);

// The save section of the previous screen, and the ports the story's battles and partner routines
// play their scenes through (story_scene_ports.cpp).
std::unique_ptr<game::save::SectionSerializer>
makeScreensSerializer(game::story::ScreenHistory& screens);
std::unique_ptr<game::story::StoryBattlePort> makeSceneBattlePort(StoryScenesContext& scenes);
std::unique_ptr<game::story::PartnerScenePort> makeScenePartnerPort(StoryScenesContext& scenes);

} // namespace dwe::session
