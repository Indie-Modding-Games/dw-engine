#pragma once

#include <CoreError.hpp>
#include <NewGameInterview.hpp>
#include <Ruleset.hpp>
#include <StoryDialogue.hpp>
#include <VirtualFileSystem.hpp>

#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::app {

// The naming box (script_menu.c: setupNameSelectorBox, tickNamingBox): how many letters a name
// takes and the letters' grid, row by row, `columns` letters each (a space is an empty cell). The
// first half of the rows is the grid's left side, the second half its right side.
struct NamingPage {
  std::string name;
  std::vector<std::string> rows;
  bool afterRows = false;
};
struct NamingRules {
  std::size_t length = 0;
  std::size_t columns = 0;
  std::vector<std::string> rows;
  std::string rowsPage;
  std::map<std::string, std::vector<NamingPage>, std::less<>> pages;
  std::vector<std::string> typedBeyondPages;
  // The American version's delete: with the name full it takes two letters back (namingDeleteLast
  // steps back before it clears, from a position that stopped at the last letter).
  bool fullDeleteTakesTwo = false;
  // The "Optional partner name" option (not a rule of the ruleset): OK with no name keeps the
  // partner's species name.
  bool partnerMayStayUnnamed = false;
  // A held movement key moves again after `repeatDelayFrames` frames and then every `repeatFrames`
  // (script_common.c: the input's repeat counter), with `frameTicks` engine ticks a frame.
  std::uint32_t repeatDelayFrames = 0;
  std::uint32_t repeatFrames = 0;
  std::uint32_t frameTicks = 1;
};

// The sounds of the opening and of the naming box (sound.c: playSound): the cursor moving, a
// confirm (a page, a choice, a letter), and a press that is refused.
struct SceneSounds {
  game::story::DialogueSound cursor;
  game::story::DialogueSound confirm;
  game::story::DialogueSound refused;
};

// The old Digimon of the new game's opening (new_game.c: loadNewGameScene, tickNewGameJijimon):
// its species, where it stands in the original's axes, the clip it starts with, the frame it turns
// to the player on and the clip it plays then, and its turn: from `yaw` to `turnedYaw`, in 4096ths
// of a turn as the original.
struct InterviewHost {
  std::string species;
  glm::vec3 position{0.0F};
  std::uint32_t clip = 0;
  std::uint32_t turnFrame = 0;
  std::uint32_t turnedClip = 0;
  std::int32_t yaw = 0;
  std::int32_t turnedYaw = 0;
};

// The new_game_scene section (rules/<id>/new_game_scene.yaml): the opening's questions before the
// first map (main.c: newGameScene, script_menu.c: newGameStateMachine).
struct NewGameSceneRules {
  // MAPHEAD's line table of the opening's lines (resolveMapHeadEntry(0x4D6, ...)).
  std::int32_t lines = 0;
  // The partner each answer picks, by the answer's number (main.c: main, readPStat(0xFE)).
  std::vector<std::string> partners;
  // The fade in at the start and the fade out at the end, in frames (fadeFromBlack(0x14),
  // fadeToBlack(0x28)).
  std::uint32_t fadeInFrames = 0;
  std::uint32_t fadeOutFrames = 0;
  // Engine ticks per frame of the scene (its loop waits VSync(3)).
  std::uint32_t frameTicks = 1;
  // How far in front of the origin the camera is (GsSetRefView2: vpz -0x1068).
  float cameraDistance = 0.0F;
  // The projection distance over the original's 240 lines (GsSetProjection), which gives the field
  // of view, and the line the projection is centred on (DRAWING_OFFSET_Y).
  float cameraProjection = 0.0F;
  float cameraCentreLine = 0.0F;
  InterviewHost host;
  SceneSounds sounds;
  NamingRules naming;
  // A pack's interview (data/new_game_interview), asked instead of the original's questions.
  std::optional<session::NewGameInterview> interview;
};

inline constexpr std::string_view NewGameSceneSection = "new_game_scene";

core::Result<NewGameSceneRules> readNewGameSceneRules(const ruleset::Section& section);

// The section of a ruleset of the packs; nothing when the ruleset has none (a new game then starts
// without the opening's questions) or it cannot be read (with a warning).
std::optional<NewGameSceneRules> loadNewGameSceneRules(const assets::VirtualFileSystem& files,
                                                       std::string_view rulesetId);

} // namespace dwe::app
