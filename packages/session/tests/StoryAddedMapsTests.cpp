#include <ScriptVm.hpp>
#include <SessionStoryLua.hpp>
#include <SessionStoryMusicApi.hpp>
#include <StoryOrders.hpp>
#include <StoryPorts.hpp>
#include <StoryRunner.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "story_lua_fixture.hpp"

using dwe::game::story::StartTiming;
using dwe::game::story::StoryRunner;
using story_play::Recorder;

namespace {

// The base's map table: one map of the original, number 3.
constexpr std::string_view BaseMaps = R"(maps:
- {id: "town", index: 3, filename: "TOWN", images_8bpp: 1, images_4bpp: 0, flags: 128, sound_id: 2, fixed_time_of_day: false, has_npcs: true, doors: null, toilet: null, loading_name: 0}
doors: []
toilets: []
map_names: []
light_updates: []
)";

constexpr std::string_view BaseMapHead = R"lua(-- dwx lua 4: a module of the tests
local story <const> = story
return { script = 0, sections = { [3] = function()
  story.set_script(1, 3)
  story.set_trigger(1)
  return story.ENDED
end } }
)lua";

// Two added maps: the meadow with its story, the cave without one.
constexpr std::string_view ModMaps = R"(maps:
- {id: "my_mod:meadow", filename: "", images_8bpp: 0, images_4bpp: 0, flags: 0, sound_id: 4, fixed_time_of_day: true, has_npcs: true, doors: null, toilet: null, loading_name: 0}
- {id: "my_mod:cave", filename: "", images_8bpp: 0, images_4bpp: 0, flags: 0, sound_id: 4, fixed_time_of_day: true, has_npcs: false, doors: null, toilet: null, loading_name: 0}
)";

constexpr std::string_view MeadowStory = R"lua(
return {
  on_enter = function()
    story.set_bgm(12)
    if not story.trigger(20) then
      story.set_trigger(5)
    end
  end,
  sections = {
    [0xFE] = function()
      story.set_var(3, 1)
      return story.ENDED
    end,
    [0x10] = function()
      story.set_trigger(7)
      story.delay(2)
      return story.ENDED
    end,
    [0x11] = function()
      story.set_var(10, story.map_number("my_mod:meadow"))
      story.set_var(11, story.map_number("town"))
      return story.warp_to("my_mod:cave", 2, 0xFF)
    end,
    [0x12] = function()
      return story.warp_to("nowhere", 0, 0xFF)
    end,
  },
}
)lua";

class RecordedMusic final : public dwe::game::story::MusicPort {
public:
  void playBgm(std::int64_t font) override { fonts.push_back(font); }
  void resetBgm() override {}

  std::vector<std::int64_t> fonts;
};

class RecordedMapChanges final : public dwe::game::story::MapChangePort {
public:
  void startMapChange(std::int32_t map, std::int32_t exit, bool /*showName*/) override {
    changes.emplace_back(map, exit);
  }

  std::vector<std::pair<std::int32_t, std::int32_t>> changes;
};

// The base pack and a mod that adds two maps; the VFS points into the memory.
struct AddedMapPacks {
  dwe::assets::MemoryFileSystem memory;
  std::unique_ptr<dwe::assets::VirtualFileSystem> files;
};

std::unique_ptr<AddedMapPacks> addedMapPacks() {
  auto packs = std::make_unique<AddedMapPacks>();
  dwe::assets::MemoryFileSystem& memory = packs->memory;
  memory.addFile("base/pack.yaml", "id: base\nversion: 0.1.0\nlayer: base\n");
  memory.addFile("base/data/maps.yaml", std::string{BaseMaps});
  memory.addFile("base/story/000.lua", std::string{BaseMapHead});
  memory.addFile("mod/pack.yaml",
                 "id: my_mod\nversion: 0.1.0\nlayer: mods\npriority: 0\napi: \"1.x\"\n");
  memory.addFile("mod/data/maps.yaml", std::string{ModMaps});
  memory.addFile("mod/map/my_mod/meadow/story.lua", std::string{MeadowStory});
  const std::array locations{dwe::assets::PackLocation{.fileSystem = &memory,
                                                       .root = "base",
                                                       .fillsGaps = false,
                                                       .origin = dwe::assets::PackOrigin::Engine},
                             dwe::assets::PackLocation{.fileSystem = &memory,
                                                       .root = "mod",
                                                       .fillsGaps = false,
                                                       .origin = dwe::assets::PackOrigin::Mod}};
  auto mounted = dwe::assets::VirtualFileSystem::mount(locations);
  REQUIRE_MESSAGE(mounted.has_value(), story_play::errorText(mounted));
  packs->files = std::make_unique<dwe::assets::VirtualFileSystem>(std::move(*mounted));
  return packs;
}

// The story VM with the flow and music orders over the packs, and a runner of one tick a frame;
// the music and the map changes it orders go to the caller's recorders, which outlive it.
class AddedMapStory {
public:
  AddedMapStory(const dwe::assets::VirtualFileSystem& files, RecordedMusic& music,
                RecordedMapChanges& changes)
      : vm_{makeVm()}, host_{*vm_, files} {
    REQUIRE(host_.publishApi(state_, orders_, sound_));
    REQUIRE(host_.publishFlowApi(orders_, [this] { return runner_ ? &*runner_ : nullptr; }));
    REQUIRE(dwe::session::publishStoryMusic(*vm_, music));
    auto runner = StoryRunner::create(host_, 1, {.state = &state_, .mapChange = &changes});
    REQUIRE(runner.has_value());
    runner_.emplace(std::move(*runner));
  }
  AddedMapStory(const AddedMapStory&) = delete;
  AddedMapStory& operator=(const AddedMapStory&) = delete;
  AddedMapStory(AddedMapStory&&) = delete;
  AddedMapStory& operator=(AddedMapStory&&) = delete;
  ~AddedMapStory() = default;

  void settle() {
    for (int tick = 0; tick < 200 && runner_->busy(); ++tick) {
      runner_->tick();
    }
  }

  [[nodiscard]] StoryRunner& runner() { return *runner_; }
  [[nodiscard]] dwe::session::StoryLuaHost& host() { return host_; }
  [[nodiscard]] const std::vector<std::string>& events() const { return recorder_.events; }
  [[nodiscard]] story_play::RecordedState& state() { return state_; }

private:
  static std::unique_ptr<dwe::script::ScriptVm> makeVm() {
    auto vm = dwe::script::ScriptVm::create(story_play::TestLimits);
    REQUIRE(vm.has_value());
    return std::move(*vm);
  }

  Recorder recorder_;
  story_play::RecordedState state_{recorder_};
  story_play::RecordedSound sound_{recorder_};
  story_play::SeededRandom random_;
  std::unique_ptr<dwe::script::ScriptVm> vm_;
  dwe::game::story::StoryOrders orders_{state_, random_, story_play::OriginalRules};
  dwe::session::StoryLuaHost host_;
  std::optional<StoryRunner> runner_;
};

std::int32_t numberOf(AddedMapStory& story, std::string_view map) {
  const std::optional<std::int32_t> number = story.host().modules().mapNumber(map);
  REQUIRE(number.has_value());
  return *number;
}

} // namespace

TEST_CASE("an added map's story module runs its map head, music included, and its sections") {
  const auto packs = addedMapPacks();
  RecordedMusic music;
  RecordedMapChanges changes;
  AddedMapStory story{*packs->files, music, changes};
  const std::int32_t meadow = numberOf(story, "my_mod:meadow");
  CHECK(meadow > 3);

  story.runner().enterMap(meadow);
  story.settle();
  CHECK(music.fonts == std::vector<std::int64_t>{12});
  REQUIRE(story.events().size() >= 2);
  CHECK(story.events()[0] == "trigger 5 = 1");
  CHECK(story.events()[1] == "var 3 = 1");
  CHECK(story.runner().map().scriptsMap(meadow));

  // An NPC whose script_id is 0x10, or a cell of that value.
  REQUIRE(story.runner().requestMapSection(0x10, StartTiming::Now) ==
          dwe::game::story::RequestOutcome::Accepted);
  story.settle();
  CHECK(std::ranges::contains(story.events(), "trigger 7 = 1"));

  // The original's maps keep their head in story/000.
  story.runner().enterMap(3);
  story.settle();
  CHECK(std::ranges::contains(story.events(), "trigger 1 = 1"));
  CHECK(story.runner().map().scriptsMap(3));
}

TEST_CASE("warp_to and map_number take a map's id, an added map's too") {
  const auto packs = addedMapPacks();
  RecordedMusic music;
  RecordedMapChanges changes;
  AddedMapStory story{*packs->files, music, changes};
  const std::int32_t meadow = numberOf(story, "my_mod:meadow");
  const std::int32_t cave = numberOf(story, "my_mod:cave");
  story.runner().enterMap(meadow);
  story.settle();

  REQUIRE(story.runner().requestMapSection(0x11, StartTiming::Now) ==
          dwe::game::story::RequestOutcome::Accepted);
  CHECK(story.state().variable(10).value_or(-1) == meadow);
  CHECK(story.state().variable(11).value_or(-1) == 3);
  REQUIRE(changes.changes.size() == 1);
  CHECK(changes.changes.front() == std::pair{cave, 2});

  // The cave has no story module: entering it ends the change, with nothing of its own.
  story.runner().enterMap(cave);
  story.settle();
  CHECK_FALSE(story.runner().busy());
  CHECK_FALSE(story.runner().map().scriptsMap(cave));
}

TEST_CASE("warp_to a map id data/maps lacks fails the section") {
  const auto packs = addedMapPacks();
  RecordedMusic music;
  RecordedMapChanges changes;
  AddedMapStory story{*packs->files, music, changes};
  story.runner().enterMap(numberOf(story, "my_mod:meadow"));
  story.settle();
  static_cast<void>(story.runner().requestMapSection(0x12, StartTiming::Now));
  story.settle();
  CHECK(changes.changes.empty());
  CHECK_FALSE(story.host().modules().mapNumber("nowhere").has_value());
}
