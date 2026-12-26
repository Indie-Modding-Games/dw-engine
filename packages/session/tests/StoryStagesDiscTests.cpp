#include <AssetsPak.hpp>
#include <FileSystem.hpp>
#include <StoryAdapter.hpp>
#include <StoryGameOrders.hpp>
#include <TestSupportUserAssets.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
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

// A fight a section names its enemies for, on a map with wild ones whose battle can send them off
// first, and what its section asks of the story.
struct BossRoom {
  std::string_view room;
  std::int32_t map = 0;
  SectionRef section;
  std::vector<std::int32_t> bosses;
  std::vector<std::int32_t> triggers = {};
  std::vector<std::pair<std::int32_t, std::int32_t>> variables = {};
  // What the player answers to reach the fight.
  std::optional<std::int32_t> givenItem = std::nullopt;
  std::optional<std::int64_t> pickedOption = std::nullopt;
};

// The ones a tile of the floor starts, then the ones the boss itself does.
std::vector<BossRoom> bossRooms() {
  return {
      {.room = "mayo04a", .map = 3, .section = {4, 51}, .bosses = {5}, .variables = {{1, 50}}},
      {.room = "mayo08a", .map = 9, .section = {10, 51}, .bosses = {6}, .triggers = {206}},
      {.room = "tunn02", .map = 25, .section = {26, 51}, .bosses = {8, 9, 10}, .triggers = {150}},
      {.room = "gcan08_1", .map = 43, .section = {43, 51}, .bosses = {8, 9, 10}, .triggers = {197}},
      {.room = "gcan08_2",
       .map = 128,
       .section = {123, 51},
       .bosses = {8, 9, 10},
       .triggers = {197}},
      {.room = "ogre03", .map = 48, .section = {48, 52}, .bosses = {7, 8, 9}},
      {.room = "saib02", .map = 68, .section = {65, 51}, .bosses = {5}},
      {.room = "koda00", .map = 79, .section = {76, 51}, .bosses = {5}},
      {.room = "mgen06", .map = 247, .section = {194, 53}, .bosses = {10}},
      {.room = "mgen10", .map = 254, .section = {198, 53}, .bosses = {11}, .pickedOption = 1},
      {.room = "mayo02", .map = 1, .section = {2, 6}, .bosses = {6}, .givenItem = 38},
      {.room = "mayo03", .map = 2, .section = {3, 7}, .bosses = {7}},
      {.room = "trop01", .map = 12, .section = {13, 5}, .bosses = {5}},
      {.room = "gias03", .map = 72, .section = {69, 5}, .bosses = {5}},
      {.room = "frzl08",
       .map = 95,
       .section = {91, 5},
       .bosses = {5},
       .triggers = {195},
       .variables = {{107, 15}, {29, 1}}},
      {.room = "mayo00", .map = 109, .section = {105, 6}, .bosses = {6}},
      {.room = "mist03", .map = 117, .section = {113, 5}, .bosses = {5}},
      {.room = "mist06", .map = 120, .section = {116, 5}, .bosses = {5}},
      {.room = "stic02", .map = 139, .section = {134, 9}, .bosses = {9}},
      {.room = "fact02", .map = 153, .section = {147, 9}, .bosses = {9}},
  };
}

// The orders that change the partner, the date and the map's objects: a section that asks for one
// ends there without them.
std::unique_ptr<dwe::session::SessionSystem> gameOrders(const dwe::assets::VirtualFileSystem& files,
                                                        dwe::session::StoryAdapter& story) {
  return std::make_unique<dwe::session::StoryGameOrders>(
      dwe::session::StoryGameOrdersDesc{.files = &files, .story = &story});
}

class BossRig : public StageRig {
public:
  explicit BossRig(const dwe::assets::VirtualFileSystem& files)
      : StageRig{files, "all", nullptr, &gameOrders} {}
  [[nodiscard]] StoryMapCast& cast() { return *cast_; }
};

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

TEST_CASE("the user's disc, extracted: a boss sent off the map comes back for its own fight") {
  const std::optional<std::filesystem::path> folder = dwe::test_support::userContent();
  if (!folder) {
    return;
  }
  const auto content = mountStagesContent(*folder);
  for (const BossRoom& room : bossRooms()) {
    CAPTURE(room.room);
    BossRig rig{*content->files};
    rig.app().confirmTexts(true);
    rig.enterMap(room.map);
    for (const std::int32_t trigger : room.triggers) {
      REQUIRE(rig.story().state().setTrigger(trigger, true).has_value());
    }
    for (const auto& [variable, value] : room.variables) {
      REQUIRE(rig.story().state().setVariable(variable, value).has_value());
    }
    if (room.givenItem) {
      rig.app().giveItem(*room.givenItem);
    }
    if (room.pickedOption) {
      rig.app().pickOption(*room.pickedOption);
    }
    const std::vector<std::int64_t> bosses = rig.cast().sendOff(room.bosses);
    // Some of them fight only on a few talks of a hundred.
    constexpr int Talks = 200;
    for (int talk = 0; talk < Talks && rig.log().battles.empty(); ++talk) {
      rig.play(room.section, EventFrames);
    }
    REQUIRE_FALSE(rig.log().battles.empty());
    const auto& battle = rig.log().battles.front();
    CHECK(battle.predefined);
    std::vector<std::int64_t> enemies = battle.enemies;
    std::ranges::sort(enemies);
    CHECK(enemies == bosses);
    CHECK_FALSE(rig.trigger(1));
    CHECK(rig.variable(250) == 0);

    // Beaten, it stays off after another battle with the wild ones.
    rig.cast().beat(bosses);
    static_cast<void>(rig.cast().sendOff({}));
    for (const std::int32_t boss : room.bosses) {
      CHECK_FALSE(rig.cast().bringBack(boss));
      CHECK_FALSE(rig.story().npcs().npcEntity(boss).has_value());
    }
  }
}
