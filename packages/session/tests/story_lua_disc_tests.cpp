// Runs only when DWE_CONTENT names a content folder that dwx extracted (packages/tooling/dev.sh
// mounts it). Plays every section of the event scripts through the StoryRunner and StoryLuaHost and
// checks its effects against a reference interpreter of the listings. Nothing read from the disc is
// printed but counts.
//
// The ops the story API does not publish yet are recorded stubs of this test only: each records
// its call and gives back nil, except the reads of the IF tests and set_selection, which answer
// from the run's world, and warp_to and teleport, which end the script. call_routine (and every
// other op that runs code of the original elsewhere) is a recorded call with no nested execution,
// in Lua and in the reference alike.

#include <ApiRegistry.hpp>
#include <AssetsPak.hpp>
#include <CoreYaml.hpp>
#include <DigimonTable.hpp>
#include <FileSystem.hpp>
#include <OriginalIndex.hpp>
#include <ScriptDisassembly.hpp>
#include <ScriptListing.hpp>
#include <ScriptStoryApiNames.hpp>
#include <SessionStoryLua.hpp>
#include <TestSupportUserAssets.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <initializer_list>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "LogCounter.hpp"
#include "StoryLuaReference.hpp"
#include "story_lua_fixture.hpp"
#include "story_lua_harness.hpp"

namespace script = dwe::formats::script;
namespace api = dwe::session::story_api;
using script::FlowRole;
using script::ScriptListing;
using story_lua::World;
using story_play::Played;
using story_play::SectionRef;
using story_play::StoryPlay;
using story_reference::Reference;
using story_reference::ReferenceRun;

namespace {

constexpr std::uint32_t Seeds = 2;
// The original's script stack holds 8 frames (script_interp.c: pushScriptStack).
constexpr std::size_t OriginalStackFrames = 8;
// The loop of the training sections: script 49 section 0x52 jumps to section 0x33 of one of
// scripts 199 to 202, which jumps back.
constexpr SectionRef LoopStart{.script = 49, .section = 0x52};
// Each round adds 1 to variable 123 and section 0x52 leaves the loop at 20, so a run from 0 makes
// 20 rounds, 40 tail jumps, when no other way out is taken.
constexpr std::int64_t LoopCounter = 123;
constexpr std::size_t LoopRounds = 20;
constexpr std::uint32_t LoopSeeds = 16;
constexpr std::size_t LoopEventLimit = 20'000;

std::string readDiscText(const std::filesystem::path& path) {
  std::ifstream file{path, std::ios::binary};
  std::ostringstream text;
  text << file.rdbuf();
  return text.str();
}

// MAPHEAD's listing as script 0 and DG's as scripts 1 on.
std::map<std::uint16_t, ScriptListing> readListings(const std::filesystem::path& base) {
  std::map<std::uint16_t, std::filesystem::path> paths{{0, base / "script" / "maphead.yaml"}};
  for (const auto& entry : std::filesystem::directory_iterator{base / "script" / "dg"}) {
    const std::string stem = entry.path().stem().string();
    if (!stem.empty() && std::ranges::all_of(stem, [](char c) { return c >= '0' && c <= '9'; })) {
      paths.emplace(static_cast<std::uint16_t>(std::stoi(stem)), entry.path());
    }
  }
  std::map<std::uint16_t, ScriptListing> listings;
  for (const auto& [id, path] : paths) {
    CAPTURE(path.string());
    const auto yaml = dwe::core::parseYaml(readDiscText(path));
    REQUIRE(yaml.has_value());
    auto listing = script::readScriptListing(*yaml);
    REQUIRE_MESSAGE(listing.has_value(), story_play::errorText(listing));
    listings.emplace(id, std::move(*listing));
  }
  return listings;
}

// The stubs of the ops the story API does not publish, and PLAYER and PARTNER.
class Stubs {
public:
  explicit Stubs(StoryPlay& play) : recorder_{&play.recorder()} {
    dwe::script::ApiRegistry registry = play.vm().api();
    REQUIRE(
        registry.publishValue(dwe::session::StoryNamespace, "PLAYER", story_play::PlayerEntity));
    REQUIRE(
        registry.publishValue(dwe::session::StoryNamespace, "PARTNER", story_play::PartnerEntity));
    const auto read = [this, &registry](std::string_view name, auto answer) {
      REQUIRE(registry.publish(
          dwe::session::StoryNamespace, name,
          [this, name,
           answer](const dwe::script::ApiCall& call) -> dwe::core::Result<dwe::script::ApiValue> {
            const auto operand =
                call.arguments().empty() ? dwe::core::Result<std::int64_t>{0} : call.integer(0);
            if (!operand) {
              return std::unexpected{operand.error()};
            }
            if (name != "has_condition" &&
                (*operand < 0 || std::cmp_greater_equal(*operand, story_lua::TableSize))) {
              return dwe::core::fail(std::format("{} has no entry {}", name, *operand));
            }
            return answer(*world_, static_cast<std::size_t>(*operand));
          }));
    };
    using dwe::script::ApiValue;
    read("stat", [](const World& world, std::size_t n) {
      return ApiValue{std::int64_t{world.stats.at(n)}};
    });
    read("cards", [](const World& world, std::size_t n) {
      return ApiValue{std::int64_t{world.cards.at(n)}};
    });
    read("items", [](const World& world, std::size_t n) {
      return ApiValue{std::int64_t{world.items.at(n)}};
    });
    read("knows_move",
         [](const World& world, std::size_t n) { return ApiValue{world.moves.at(n)}; });
    read("has_condition", [](const World& world, std::size_t mask) {
      return ApiValue{(world.condition & mask) != 0};
    });
    read("money",
         [](const World& world, std::size_t /*n*/) { return ApiValue{std::int64_t{world.money}}; });
    // The «cancel closes the choice» improvement is off: the original's cancel, as the reference.
    REQUIRE(registry.publish(dwe::session::StoryNamespace, "cancel_closes_choice",
                             [](const dwe::script::ApiCall&) -> dwe::core::Result<ApiValue> {
                               return ApiValue{false};
                             }));
    REQUIRE(registry.publish(
        dwe::session::StoryNamespace, "set_selection",
        [this](const dwe::script::ApiCall& call) -> dwe::core::Result<ApiValue> {
          const auto key = call.text(0);
          const auto count = call.integer(1);
          if (!key || !count) {
            return dwe::core::fail("set_selection takes a text key and a count");
          }
          if (!recorder_->record(std::format("set_selection({},{})", *key, *count))) {
            return dwe::core::fail(std::string{story_play::LimitReached});
          }
          const std::uint32_t pick = world_->picks.at(picked_++ % world_->picks.size());
          return ApiValue{static_cast<std::int64_t>(pick % static_cast<std::uint32_t>(*count + 1))};
        }));
    for (unsigned code = 0; code <= 0xFF; ++code) {
      const auto opcode = static_cast<std::uint8_t>(code);
      const std::string_view op = script::opcodeName(opcode);
      const std::string_view name = op.empty() ? op : script::storyFunctionName(op);
      if (name.empty() || registry.isPublished(dwe::session::StoryNamespace, name)) {
        continue;
      }
      const bool endsScript = script::opcodeFlowRole(opcode) == FlowRole::MapChange;
      stubbed_.insert(std::string{name});
      REQUIRE(registry.publish(dwe::session::StoryNamespace, name,
                               story_play::recordedCall(*recorder_, std::string{name},
                                                        endsScript ? ApiValue{true} : ApiValue{})));
    }
  }

  void reset(const World& world) {
    world_ = &world;
    picked_ = 0;
  }

  // Whether an event is a call of a stub.
  [[nodiscard]] bool isStubCall(std::string_view event) const {
    const std::size_t open = event.find('(');
    return open != std::string_view::npos && stubbed_.contains(std::string{event.substr(0, open)});
  }

private:
  story_play::Recorder* recorder_;
  const World* world_ = nullptr;
  std::size_t picked_ = 0;
  std::set<std::string> stubbed_;
};

std::vector<std::int64_t> variablesOf(const World& world) {
  return {world.vars.begin(), world.vars.end()};
}

Played playIn(StoryPlay& play, Stubs& stubs, SectionRef section, const World& world,
              std::uint32_t seed, std::size_t eventLimit) {
  play.state().reset(world.triggers, variablesOf(world));
  stubs.reset(world);
  play.recorder().limit = eventLimit;
  return play.play(section, seed);
}

// Equal runs: the same status and the same events. A cut is a run that reached the event limit,
// so two cut runs both hold exactly that many events.
bool sameEffects(const Played& played, const story_lua::Outcome& expected, std::size_t eventLimit) {
  if (played.status == "cut" && expected.status == "cut" &&
      (played.events.size() != eventLimit || expected.events.size() != eventLimit)) {
    return false;
  }
  return played.status == expected.status && played.events == expected.events;
}

std::string describe(const std::vector<std::string>& events, std::string_view status) {
  std::string out = std::string{status} + ":";
  for (const std::string& event : events) {
    out += " " + event;
  }
  return out;
}

struct Mounted {
  dwe::assets::DiskFileSystem disk;
  std::unique_ptr<dwe::assets::VirtualFileSystem> files;
  // The disc species' ids by number, as the lifter names them in the scripts.
  std::vector<std::string> species;
};

std::unique_ptr<Mounted> mountDiscContent(const std::filesystem::path& content) {
  auto mounted = std::make_unique<Mounted>();
  const auto packs = dwe::assets::findPacks(mounted->disk, content);
  REQUIRE_MESSAGE(packs.has_value(), story_play::errorText(packs));
  const auto opened =
      dwe::assets::openPacks(mounted->disk, packs->packs, dwe::assets::PackOrigin::Engine);
  REQUIRE_MESSAGE(opened.has_value(), story_play::errorText(opened));
  auto vfs = dwe::assets::VirtualFileSystem::mount(opened->locations);
  REQUIRE_MESSAGE(vfs.has_value(), story_play::errorText(vfs));
  mounted->files = std::make_unique<dwe::assets::VirtualFileSystem>(std::move(*vfs));
  const auto table =
      dwe::assets::loadDigimonTable(*mounted->files, *dwe::assets::AssetId::parse("data/digimon"));
  REQUIRE_MESSAGE(table.has_value(), story_play::errorText(table));
  const dwe::species::OriginalIndex index{*table};
  for (std::size_t number = 0; number < index.size(); ++number) {
    mounted->species.emplace_back(index.idOf(static_cast<std::int64_t>(number)).value_or(""));
  }
  return mounted;
}

// The sections' ids, each once.
std::set<std::uint16_t> sectionsOf(const ScriptListing& listing) {
  std::set<std::uint16_t> sections;
  for (const script::ListingSection& section : listing.sections) {
    sections.insert(section.id);
  }
  return sections;
}

// The extracted story played with the stubs: its listings, its packs and a count of the runs past
// the guard of the return stack.
struct DiscStory {
  explicit DiscStory(const std::filesystem::path& content)
      : listings{readListings(content / "base")}, mounted{mountDiscContent(content)},
        play{*mounted->files}, stubs{play},
        tooDeep{dwe::session::testing::countLogLinesWith("past the guard of")} {}

  std::map<std::uint16_t, ScriptListing> listings;
  std::unique_ptr<Mounted> mounted;
  StoryPlay play;
  Stubs stubs;
  std::shared_ptr<const std::size_t> tooDeep;
};

// What the runs of every section add up to.
struct Tally {
  std::size_t runs = 0;
  std::size_t agreeing = 0;
  std::size_t publishedOnly = 0;
  std::size_t withStubs = 0;
  std::size_t cutOnBoth = 0;
  std::size_t cutOnOne = 0;
  std::size_t deepestStack = 0;
  std::size_t deepestStackAtFileJump = 0;
  std::uint32_t deepestLink = 0;
  std::size_t mapheadCalls = 0;
  std::size_t mapheadBranches = 0;

  // Checks one run against the reference's and counts it.
  void add(const Played& played, const ReferenceRun& expected, const Stubs& stubs, SectionRef ref) {
    ++runs;
    const bool agrees = sameEffects(played, expected.outcome, story_lua::EventLimit);
    agreeing += agrees ? 1 : 0;
    CHECK_MESSAGE(agrees, "lua ", describe(played.events, played.status), " (", played.failure,
                  ")\nreference ", describe(expected.outcome.events, expected.outcome.status));
    const bool stubbed = std::ranges::any_of(
        played.events, [&](const std::string& event) { return stubs.isStubCall(event); });
    (stubbed ? withStubs : publishedOnly) += 1;
    const bool luaCut = played.status == "cut";
    const bool referenceCut = expected.outcome.status == "cut";
    cutOnBoth += luaCut && referenceCut ? 1 : 0;
    cutOnOne += luaCut != referenceCut ? 1 : 0;
    CHECK_MESSAGE(luaCut == referenceCut, "cut on one side: ", ref.script, ":", ref.section,
                  " lua ", played.status, " (", played.failure, "), reference ",
                  expected.outcome.status);
    deepestStack = std::max(deepestStack, expected.deepestStack);
    deepestStackAtFileJump = std::max(deepestStackAtFileJump, expected.deepestStackAtFileJump);
    if (played.status != "cut" && expected.outcome.status != "cut") {
      CHECK(played.deepestLink == expected.deepestStackAtFileJump);
    }
    deepestLink = std::max(deepestLink, played.deepestLink);
    mapheadCalls += expected.mapheadCalls;
    mapheadBranches += expected.mapheadBranchesAfterReturn;
  }
};

} // namespace

TEST_CASE("the user's disc, extracted: every story section plays as its listing runs") {
  const std::optional<std::filesystem::path> content = dwe::test_support::userContent();
  if (!content) {
    MESSAGE("DWE_CONTENT is not set: skipping the test on extracted content");
    return;
  }
  DiscStory disc{*content};

  Tally tally;
  for (const auto& [id, listing] : disc.listings) {
    for (const std::uint16_t section : sectionsOf(listing)) {
      for (std::uint32_t seed = 1; seed <= Seeds; ++seed) {
        const SectionRef ref{.script = id, .section = section};
        CAPTURE(id);
        CAPTURE(section);
        CAPTURE(seed);
        const World world = story_lua::randomWorld(seed);
        Reference reference{disc.listings, world, seed, story_lua::EventLimit,
                            disc.mounted->species};
        const ReferenceRun expected = reference.run(ref);
        const Played played =
            playIn(disc.play, disc.stubs, ref, world, seed, story_lua::EventLimit);
        tally.add(played, expected, disc.stubs, ref);
      }
    }
  }
  MESSAGE("story runs: ", tally.runs, ", agreeing ", tally.agreeing, "; (i) only published ops ",
          tally.publishedOnly, ", (ii) with stubs ", tally.withStubs, "; cut on both sides ",
          tally.cutOnBoth, ", on one side ", tally.cutOnOne);
  MESSAGE("deepest return stack ", tally.deepestStack, ", at a jump_to_file ",
          tally.deepestStackAtFileJump, ", deepest link of a jump ", tally.deepestLink,
          "; jump_and_link in MAPHEAD ", tally.mapheadCalls,
          ", MAPHEAD branches after their return ", tally.mapheadBranches);
  CHECK(tally.runs == tally.agreeing);
  CHECK(tally.cutOnOne == 0);
  CHECK(tally.publishedOnly > 0);
  CHECK(tally.deepestStack <= OriginalStackFrames);
  CHECK(tally.deepestLink <= OriginalStackFrames);
  CHECK(*disc.tooDeep == 0);
}

TEST_CASE("the user's disc, extracted: the training loop of script 49 runs as tail jumps") {
  const std::optional<std::filesystem::path> content = dwe::test_support::userContent();
  if (!content) {
    MESSAGE("DWE_CONTENT is not set: skipping the test on extracted content");
    return;
  }
  DiscStory disc{*content};
  std::size_t mostRounds = 0;
  std::size_t mostJumps = 0;
  std::size_t peakSections = 0;
  for (std::uint32_t seed = 1; seed <= LoopSeeds; ++seed) {
    CAPTURE(seed);
    World world = story_lua::randomWorld(seed);
    world.vars.at(LoopCounter) = 0;
    Reference reference{disc.listings, world, seed, LoopEventLimit, disc.mounted->species};
    const ReferenceRun expected = reference.run(LoopStart);
    const Played played = playIn(disc.play, disc.stubs, LoopStart, world, seed, LoopEventLimit);
    CHECK(played.status != "cut");
    CHECK_MESSAGE(sameEffects(played, expected.outcome, LoopEventLimit), "lua ", played.status, " ",
                  played.failure, ", reference ", expected.outcome.status);
    CHECK(played.deepestLink == 0);
    CHECK(played.peakSections == 1);
    const auto rounds =
        static_cast<std::size_t>(std::ranges::count_if(played.events, [](const std::string& event) {
          return event.starts_with("jump_to_file(49,");
        }));
    mostRounds = std::max(mostRounds, rounds);
    mostJumps = std::max(mostJumps, played.fileJumps);
    peakSections = std::max(peakSections, played.peakSections);
  }
  MESSAGE("most rounds of the loop in one run: ", mostRounds, ", tail jumps ", mostJumps,
          ", most sections open at once ", peakSections);
  CHECK(mostRounds == LoopRounds);
  CHECK(mostJumps >= 2 * LoopRounds);
  CHECK(*disc.tooDeep == 0);
}

// The op names are checked against the emitter's in story_lua_tests.cpp; the values and the reads
// are not ops, so the modules show the emitter writes them.
TEST_CASE("the user's disc, extracted: the modules use the story values and reads by name") {
  const std::optional<std::filesystem::path> content = dwe::test_support::userContent();
  if (!content) {
    MESSAGE("DWE_CONTENT is not set: skipping the test on extracted content");
    return;
  }
  std::string modules;
  for (const auto& entry : std::filesystem::directory_iterator{*content / "base" / "story"}) {
    if (entry.path().extension() == ".lua") {
      modules += readDiscText(entry.path());
    }
  }
  for (const std::string_view name : {api::Ended, api::Trigger, api::Variable}) {
    CAPTURE(name);
    CHECK(modules.contains(std::format("story.{}", name)));
  }
  // The listing's words for the player and the variables never reach the Lua.
  CHECK(modules.contains("story.PLAYER"));
  CHECK_FALSE(modules.contains("TAMER"));
  CHECK_FALSE(modules.contains("pstat"));
}
