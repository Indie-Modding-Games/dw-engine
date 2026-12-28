#include <CollectionRecord.hpp>
#include <GameSession.hpp>
#include <TournamentAdapter.hpp>
#include <TournamentOutlook.hpp>
#include <TournamentRegistration.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <vector>

#include "OutlookRig.hpp"
#include "session_fixture.hpp"

namespace {

namespace session = dwe::session;
using namespace session::testing::outlook_rig;
using session::CupState;
using session::OutlookCup;
using session::testing::TestPacks;
using Days = std::vector<std::int32_t>;

} // namespace

TEST_CASE("the calendar's cups: their days, and unknown, closed, open and won by the story") {
  const TestPacks packs = outlookPacks();
  const Outlook made = outlookOn(packs);

  // The class never held is not told of; the others are, in the table's order.
  REQUIRE(made.cups().size() == 5);
  const OutlookCup first = made.cup(0, 0);
  CHECK(first.days == Days{0, 1});
  CHECK(first.state == CupState::Open);
  CHECK(first.admitsPartner);
  // A closed class is named before any of its rivals is met; a special cup gives only its days.
  CHECK(made.cup(1, 1).state == CupState::Closed);
  CHECK(made.cup(1, 1).progress.rivalsNeeded == 2);
  OutlookCup unknown;
  unknown.days = {1, 15};
  CHECK(made.cup(-1, 15) == unknown);

  made.set(RecruitTrigger + 0x16);
  const OutlookCup closed = made.cup(11, 15);
  CHECK(closed.name == "Fire Cup");
  CHECK(closed.state == CupState::Closed);
  CHECK(closed.admitsPartner);
  CHECK(closed.progress ==
        dwe::game::tournament::CupProgress{.rivals = 1, .rivalsNeeded = 2, .recruitsNeeded = 1});
  made.set(RecruitTrigger + 0x17);
  CHECK(made.cup(11, 15).state == CupState::Closed);
  made.set(RecruitTrigger + 0x14);
  CHECK(made.cup(11, 15).state == CupState::Open);
  made.set(WonTrigger + 11);
  CHECK(made.cup(11, 15).state == CupState::Won);
}

TEST_CASE("the calendar's cups: one with a counter of its own, and a pack's") {
  const TestPacks packs = outlookPacks();
  const Outlook made = outlookOn(packs);

  // The schedule lists no day for it: the rules say when its own counter holds it.
  constexpr std::int32_t BeetleDay = 21;
  // It asks for nothing, so it is always open: a secret all the same until a rival is met or the
  // partner is entered. The arena's lists would have it open to another species.
  CHECK(made.cup(-1, BeetleDay).state == CupState::Unknown);
  made.set(RegisteredTrigger);
  REQUIRE(made.story->state().setVariable(CupVariable, 22).has_value());
  CHECK(made.cup(22, BeetleDay).state == CupState::Open);
  made.set(RegisteredTrigger, false);
  CHECK(made.cup(-1, BeetleDay).state == CupState::Unknown);
  made.set(RecruitTrigger + 0x1E);
  CHECK(made.cup(22, BeetleDay).state == CupState::Open);
  CHECK(made.cup(22, BeetleDay).admitsPartner);
  // Its trigger as a won cup is the registration's, so its win is kept by id.
  made.set(RegisteredTrigger);
  CHECK_FALSE(made.tournament->cupWon(22));
  made.set(RegisteredTrigger, false);
  made.record->markCupWon("beetle_cup");
  CHECK(made.cup(22, BeetleDay).state == CupState::Won);
  CHECK(made.tournament->cupWon(22));

  const auto all = made.cups();
  const auto pack = std::ranges::find(all, true, &OutlookCup::added);
  REQUIRE(pack != all.end());
  CHECK(pack->name == "pack.cup");
  CHECK(pack->banner == "ui/pack/cup");
  CHECK(pack->days == Days{6});
  CHECK(pack->state == CupState::Open);
  CHECK_FALSE(pack->admitsPartner);
  made.record->markCupWon("pack_cup");
  CHECK(made.cup(pack->index, 6).state == CupState::Won);
}

TEST_CASE(
    "the calendar's cups: before the city has its arena, only the known ones held elsewhere") {
  const TestPacks packs = outlookPacks();
  const Outlook made = outlookOn(packs);
  made.set(ArenaTrigger, false);
  CHECK_FALSE(made.tournament->outlook().arenaOpen());
  CHECK(made.cups().empty());
  made.set(RecruitTrigger + 0x1E);
  REQUIRE(made.cups().size() == 1);
  CHECK(made.cups().front().index == 22);
}

TEST_CASE("the partner's entry: its cup and its day of the year, tomorrow's too") {
  constexpr std::int32_t Year = 30;
  const TestPacks packs = outlookPacks();
  const Outlook made = outlookOn(packs);
  auto& registration = made.tournament->registration();
  CHECK_FALSE(registration.entry(Year).has_value());
  REQUIRE(registration.chooseCup(11).has_value());
  REQUIRE(registration.enter(*made.game, 0).has_value());
  const std::int32_t today = made.game->clock().time().day;
  CHECK(registration.entry(Year) == session::CupEntry{.cup = 11, .day = today});
  REQUIRE(registration.enter(*made.game, 1).has_value());
  CHECK(registration.entry(Year) == session::CupEntry{.cup = 11, .day = (today + 1) % Year});
}

TEST_CASE("the calendar's cups: without the counters' scripts, only the classes are named") {
  const TestPacks packs = outlookPacks(false);
  const Outlook made = outlookOn(packs);
  CHECK(made.cup(0, 0).state == CupState::Closed);
  CHECK_FALSE(made.cup(0, 0).admitsPartner);
  CHECK(made.cup(-1, 15).state == CupState::Unknown);
}
