#include <GameClock.hpp>
#include <GameSession.hpp>
#include <SaveStorage.hpp>
#include <ScriptVm.hpp>
#include <StoryAdapter.hpp>
#include <StoryFacings.hpp>
#include <StoryGameOrders.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "session_fixture.hpp"

using dwe::session::StoryAdapter;
using dwe::session::testing::errorOf;
using dwe::session::testing::TestPacks;

namespace {

constexpr std::string_view FirstPatch = R"lua(
local story <const> = story
return { script = 3, faces = {
  vane = function()
    if story.trigger(300) then
      return nil
    end
    return ((story.hours() - 6) // 24) * 45
  end,
  sign = function() return 10 end,
  broken = function() return "north" end,
  waiting = function() story.delay(3) end,
} }
)lua";

constexpr std::string_view SecondPatch = R"lua(
return { script = 4, faces = { sign = function() return 22.5 end } }
)lua";

constexpr std::int64_t Hour = 60;
constexpr std::int64_t Day = 24 * Hour;

struct FacingGame {
  TestPacks packs{{{"story/patches/a.lua", FirstPatch}, {"story/patches/b.lua", SecondPatch}}};
  StoryAdapter* story = nullptr;
  std::unique_ptr<dwe::session::GameSession> session;

  explicit FacingGame(dwe::game::save::SaveStorage* storage = nullptr, bool started = true) {
    auto adapter =
        std::make_unique<StoryAdapter>(dwe::session::StoryAdapterDesc{.files = &packs.files()});
    story = adapter.get();
    auto orders = std::make_unique<dwe::session::StoryGameOrders>(
        dwe::session::StoryGameOrdersDesc{.files = &packs.files(), .story = story});
    std::vector<std::unique_ptr<dwe::session::SessionSystem>> systems;
    systems.push_back(std::move(adapter));
    systems.push_back(std::move(orders));
    auto desc = dwe::session::testing::testSessionDesc(packs.files());
    desc.species = dwe::session::testing::madeUpTable();
    desc.systems = std::move(systems);
    desc.storage = storage;
    auto created = dwe::session::GameSession::create(std::move(desc));
    REQUIRE_MESSAGE(created.has_value(), errorOf(created));
    session = std::move(*created);
    if (started) {
      REQUIRE(session->startNewGame().has_value());
    }
  }

  std::optional<double> facingAt(std::string_view name, std::int64_t minute) {
    session->clock().restore(minute * session->clock().rules().framesPerMinute, 0.0);
    return dwe::session::facingOf(*story, name, dwe::ruleset::elapsedMinutes(session->clock()));
  }
};

} // namespace

TEST_CASE("a piece faces where a patch says, and moves on with the day and the triggers") {
  FacingGame game;
  CHECK(game.facingAt("vane", 2 * Day + 6 * Hour) == 90.0);
  CHECK(game.facingAt("vane", 3 * Day + 5 * Hour + 59) == 90.0);
  CHECK(game.facingAt("vane", 3 * Day + 6 * Hour) == 135.0);
  // The trigger is seen within the same minute.
  REQUIRE(game.story->state().setTrigger(300, true));
  CHECK_FALSE(game.facingAt("vane", 3 * Day + 6 * Hour).has_value());
  REQUIRE(game.story->state().setTrigger(300, false));
  CHECK(game.facingAt("vane", 3 * Day + 6 * Hour) == 135.0);
}

TEST_CASE("a loaded game faces its pieces before its first tick") {
  dwe::game::save::MemorySaveStorage storage;
  constexpr dwe::game::save::SlotId Slot{.kind = dwe::game::save::SlotKind::Manual, .index = 1};
  REQUIRE(FacingGame{&storage}.session->saves().save(Slot).has_value());

  FacingGame loaded{&storage, false};
  REQUIRE(loaded.session->saves().load(Slot).has_value());
  CHECK(loaded.facingAt("vane", 2 * Day + 6 * Hour) == 90.0);
}

TEST_CASE("a name no patch gives, or whose function fails or waits, faces nowhere") {
  FacingGame game;
  CHECK_FALSE(game.facingAt("nobody", Day).has_value());
  CHECK_FALSE(game.facingAt("broken", Day).has_value());
  CHECK_FALSE(game.facingAt("waiting", Day).has_value());
  CHECK(game.facingAt("sign", Day) == 22.5);
}

TEST_CASE("the story knows whether the map shown has a piece of a name") {
  FacingGame game;
  const auto run = [&game](std::string_view code) {
    const auto ran = game.story->vm()->runString(code, "facings test");
    REQUIRE_MESSAGE(ran.has_value(), errorOf(ran));
  };
  run("assert(not story.shows_facing('vane'))");
  game.story->facings().setShown([](std::string_view name) { return name == "vane"; });
  run("assert(story.shows_facing('vane') and not story.shows_facing('sign'))");
}
