#include <AssetsPak.hpp>
#include <FileSystem.hpp>
#include <TestSupportUserAssets.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "StoryStageRig.hpp"

// The stage events of StoryStagesTests.cpp on the user's extracted content: each plays the
// original's section of an event of its stage through the story's runner and scenes, on the event's
// map with the characters the map's own head puts there, confirming every text box and winning
// every battle, and checks the triggers it leaves set (recruits and story facts).

using namespace story_stages;

namespace {

struct DiscEvent {
  std::string_view stage;
  std::int32_t map = 0;
  SectionRef section;
  std::vector<std::int32_t> sets;
  std::size_t battles = 0;
  std::vector<StoryScreen> screens;
  std::vector<MapChange> mapChanges;
  bool gameEnds = false;
  std::optional<std::int32_t> rareCharacter;

  [[nodiscard]] DiscEvent leavingFor(MapChange change) const {
    DiscEvent event = *this;
    event.mapChanges.push_back(change);
    return event;
  }
  [[nodiscard]] DiscEvent withRare(std::int32_t character) const {
    DiscEvent event = *this;
    event.rareCharacter = character;
    return event;
  }
  [[nodiscard]] DiscEvent opening(StoryScreen screen) const {
    DiscEvent event = *this;
    event.screens.push_back(screen);
    return event;
  }
};

DiscEvent talk(std::string_view stage, std::int32_t map, SectionRef section,
               std::vector<std::int32_t> sets) {
  return {.stage = stage,
          .map = map,
          .section = section,
          .sets = std::move(sets),
          .battles = 0,
          .screens = {},
          .mapChanges = {},
          .gameEnds = false,
          .rareCharacter = std::nullopt};
}

DiscEvent fight(std::string_view stage, std::int32_t map, SectionRef section,
                std::vector<std::int32_t> sets) {
  DiscEvent event = talk(stage, map, section, std::move(sets));
  event.battles = 1;
  return event;
}

// One event per stage, E0 first: the new game's opening, a recruit won in a fight, the tunnel's
// boss, a recruit of the mountain, the bird's trips, the whale's fortress, a recruit of the
// factory, one met in the optional modules, the ending and a fight of the post-game.
std::vector<DiscEvent> discEvents() {
  DiscEvent ending =
      talk("stage_8", 236, {.script = 192, .section = 51}, {}).opening(StoryScreen::ClearSave);
  ending.gameEnds = true;
  return {
      talk("stage_1", 204, {.script = 164, .section = 54}, {54, 55, 75})
          .leavingFor({.map = 238, .exit = 9}),
      fight("stage_1", 109, {.script = 105, .section = 6}, {203}),
      fight("stage_2", 31, {.script = 31, .section = 51}, {106, 209, 230}),
      fight("stage_3", 19, {.script = 20, .section = 5}, {213}).withRare(5),
      talk("stage_4", 207, {.script = 167, .section = 81}, {89})
          .opening(StoryScreen::BirdTransport),
      fight("stage_5", 143, {.script = 137, .section = 51}, {150})
          .leavingFor({.map = 142, .exit = 0}),
      fight("stage_6", 153, {.script = 147, .section = 9}, {227}).withRare(9),
      talk("stage_7", 67, {.script = 64, .section = 5}, {129, 226, 266}),
      ending,
      fight("stage_9", 226, {.script = 185, .section = 5}, {285}),
  };
}

constexpr int EventFrames = 6000;

struct Content {
  dwe::assets::DiskFileSystem disk;
  std::unique_ptr<dwe::assets::VirtualFileSystem> files;
};

std::unique_ptr<Content> mountStagesContent(const std::filesystem::path& folder) {
  auto content = std::make_unique<Content>();
  auto found = dwe::assets::findPacks(content->disk, folder);
  REQUIRE_MESSAGE(found.has_value(), dwe::session::testing::errorOf(found));
  found->packs.push_back({.path = DWE_GAME_PACK, .kind = dwe::assets::FoundPack::Kind::Folder});
  const auto opened =
      dwe::assets::openPacks(content->disk, found->packs, dwe::assets::PackOrigin::Engine);
  REQUIRE_MESSAGE(opened.has_value(), dwe::session::testing::errorOf(opened));
  auto vfs = dwe::assets::VirtualFileSystem::mount(opened->locations);
  REQUIRE_MESSAGE(vfs.has_value(), dwe::session::testing::errorOf(vfs));
  content->files = std::make_unique<dwe::assets::VirtualFileSystem>(std::move(*vfs));
  return content;
}

} // namespace

TEST_CASE("the user's disc, extracted: the story's event of each stage plays to its end") {
  const std::optional<std::filesystem::path> folder = dwe::test_support::userContent();
  if (!folder) {
    return;
  }
  const auto content = mountStagesContent(*folder);
  for (const DiscEvent& event : discEvents()) {
    CAPTURE(event.section.script);
    CAPTURE(event.section.section);
    StageRig rig{*content->files, event.stage, nullptr};
    rig.app().confirmTexts(true);
    rig.enterMap(event.map, event.rareCharacter);
    rig.play(event.section, EventFrames);
    CHECK_FALSE(rig.story().scriptRunning());
    for (const std::int32_t trigger : event.sets) {
      CHECK_MESSAGE(rig.trigger(trigger), trigger);
    }
    CHECK(rig.log().battles.size() == event.battles);
    for (const auto& battle : rig.log().battles) {
      CHECK_FALSE(battle.enemies.empty());
    }
    CHECK(rig.log().screens == event.screens);
    CHECK(rig.log().mapChanges == event.mapChanges);
    CHECK(rig.log().gameEnded == event.gameEnds);
  }
}
