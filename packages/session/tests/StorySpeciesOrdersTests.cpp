#include <OriginalIndex.hpp>
#include <dwe/assets/file_system.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/game/story/npc_orders.hpp>
#include <dwe/session/story_lua.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "story_lua_fixture.hpp"

namespace {

using story_play::SectionRef;
using story_play::StoryPlay;

// The species orders a script gave, in order: "+id" loads, "-id" unloads.
class RecordedNpcs final : public dwe::game::story::NpcPort {
public:
  void loadSpeciesModel(std::string_view species) override {
    calls.push_back("+" + std::string{species});
  }
  void unloadSpeciesModel(std::string_view species) override {
    calls.push_back("-" + std::string{species});
  }
  bool spawnNpc(std::int64_t, std::int64_t, bool) override { return false; }
  bool unloadNpc(std::int64_t) override { return false; }
  bool setAutotalk(std::int64_t, bool) override { return false; }
  bool holdNpc(std::int64_t, bool) override { return false; }
  void holdAllNpcs(bool) override {}

  std::vector<std::string> calls;
};

constexpr std::string_view Module = R"lua(-- dwx lua 5: a module of the tests
local story <const> = story
local ENDED <const> = story.ENDED
return { script = 1, sections = { [1] = function()
  story.load_species_model("species_b")
  story.load_species_model(0)
  story.unload_species_model(7)
  story.unload_species_model("species_b")
  return ENDED
end } }
)lua";

} // namespace

TEST_CASE("the species orders take a species' id, and the disc's number of an older module") {
  dwe::assets::MemoryFileSystem memory;
  memory.addFile("base/pack.yaml", "id: base\nversion: 0.1.0\nlayer: base\n");
  memory.addFile("base/story/001.lua", Module);
  const std::vector<dwe::assets::PackLocation> packs{
      {.fileSystem = &memory, .root = "base", .origin = dwe::assets::PackOrigin::Engine}};
  auto files = dwe::assets::VirtualFileSystem::mount(packs);
  REQUIRE(files.has_value());
  StoryPlay play{*files};
  RecordedNpcs npcs;
  dwe::game::story::NpcOrders orders{npcs, [] {}};
  dwe::species::OriginalIndex originals;
  originals.add(0, "species_a");
  originals.add(1, "species_b");
  REQUIRE(play.host().publishNpcApi(orders, originals));

  CHECK(play.play(SectionRef{.script = 1, .section = 1}, 1).status == "ended");
  // 7 names no species: nothing is unloaded.
  CHECK(npcs.calls == std::vector<std::string>{"+species_b", "+species_a", "-species_b"});
}
