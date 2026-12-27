#include <BattleAdapter.hpp>
#include <CollectionRecord.hpp>
#include <GameSession.hpp>
#include <StoryAdapter.hpp>
#include <TournamentAdapter.hpp>
#include <TournamentOutlook.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "BattleAdapterRig.hpp"
#include "DigimonRows.hpp"
#include "adapter_fixture.hpp"
#include "session_fixture.hpp"

namespace {

namespace session = dwe::session;
using session::CupState;
using session::OutlookCup;
using session::testing::TestPacks;
using Days = std::vector<std::int32_t>;

constexpr std::int32_t WonTrigger = 15;
constexpr std::int32_t RecruitTrigger = 200;

const std::string outlookDigimonTable =
    "digimon:\n" + session::testing::digimonYamlRow("agum", 8, 3, "X");

constexpr std::string_view StadiumTable = R"(opponent_base_stats: [100, 150]
win_chances: [[50]]
grades: []
)";

// Two classes, one never on the schedule, a special cup, one with a counter of its own and a
// pack's.
constexpr std::string_view CupsTable = R"(tournaments:
- {id: grade_d, index: 0, name: Grade D, grade: D}
- {id: grade_c, index: 1, name: Grade C, grade: C}
- {id: grade_r, index: 5, name: Grade R, grade: R}
- {id: fire_cup, index: 11, name: Fire Cup, grade: F}
- {id: beetle_cup, index: 22, name: Beetle Cup, grade: Q}
- {id: pack_cup, name: pack.cup, grade: C, days: [6], banner: ui/pack/cup, entry: {stages: [champion]}}
schedule:
- {day: 0, tournaments: [grade_d]}
- {day: 1, tournaments: [grade_d, grade_c, fire_cup]}
- {day: 2, tournaments: [beetle_cup]}
- {day: 15, tournaments: [fire_cup]}
)";

struct CupLists {
  std::int32_t cup = 0;
  // Requirements, overlevel, eligible and rivals, as the script's bytes.
  std::array<std::string_view, 4> lists;
};

// A counter's script as dwx writes it: section 10's jump table to each cup's, and section 11.
std::string counterScript(std::initializer_list<CupLists> cups) {
  constexpr std::int32_t Table = 0x0100;
  constexpr std::int32_t CupAt = 0x1000;
  constexpr std::int32_t CupSize = 0x0100;
  constexpr std::int32_t Lists = 0x80;
  std::string text = "sections:\n- {id: 0x000a, at: l_0100}\n- {id: 0x000b, at: l_0900}\n"
                     "instructions:\n";
  std::string bodies;
  for (const CupLists& entry : cups) {
    const std::int32_t at = CupAt + (entry.cup * CupSize);
    text += std::format("- {{at: {0:#06x}, label: l_{0:04x}, op: jump_to, target: l_{1:04x}}}\n",
                        Table + (entry.cup * 4), at);
    bodies += std::format("- {{at: {0:#06x}, label: l_{0:04x}, op: jump_to, target: l_{1:04x}}}\n",
                          at, at + Lists);
    std::string data = std::format(
        "- {{at: {0:#06x}, label: l_{0:04x}, op: show_textbox, text: \"Cup\"}}\n", at + Lists);
    for (std::size_t list = 0; list < entry.lists.size(); ++list) {
      const auto slot = static_cast<std::int32_t>(list) + 1;
      const std::int32_t listAt = at + Lists + (slot * 0x10);
      bodies += std::format("- {{at: {:#06x}, op: jump_to, target: l_{:04x}}}\n", at + (slot * 4),
                            listAt);
      data += std::format("- {{at: {0:#06x}, label: l_{0:04x}, op: data, data: \"{1}\"}}\n", listAt,
                          entry.lists.at(list));
    }
    bodies += data;
  }
  return text + "- {at: 0x0900, label: l_0900, op: data, data: \"0c 0d ff\"}\n" + bodies;
}

// The partner is number 8. The special cup asks for two of its rivals, one of them up to 0x15.
const std::string arenaCounter =
    counterScript({{.cup = 0, .lists = {"00 00 00 ff", "fe ff", "08 ff", "fe ff"}},
                   {.cup = 1, .lists = {"02 00 00 ff", "fe ff", "09 ff", "0a 0b 0c ff"}},
                   {.cup = 11, .lists = {"02 01 15 ff", "08 ff", "09 ff", "14 16 17 ff"}},
                   {.cup = 22, .lists = {"00 00 00 ff", "fe ff", "09 ff", "fe ff"}}});
const std::string beetleCounter =
    counterScript({{.cup = 22, .lists = {"01 00 00 ff", "fe ff", "08 ff", "1e ff"}}});

struct Outlook {
  std::unique_ptr<session::GameSession> game;
  session::StoryAdapter* story = nullptr;
  session::CollectionRecord* record = nullptr;
  std::unique_ptr<session::TournamentOutlook> outlook;

  void set(std::int32_t trigger) const {
    REQUIRE(story->state().setTrigger(trigger, true).has_value());
  }
  [[nodiscard]] std::vector<OutlookCup> cups() const { return outlook->cups(*game); }
  // The cup held on this day alone or with others, by its number; the unknown one with none.
  [[nodiscard]] OutlookCup cup(std::int32_t index, std::int32_t day) const {
    const auto all = cups();
    const auto found = std::ranges::find_if(all, [&](const OutlookCup& cup) {
      return cup.index == index && std::ranges::contains(cup.days, day);
    });
    REQUIRE(found != all.end());
    return *found;
  }
};

Outlook outlookOn(const TestPacks& packs) {
  auto story =
      std::make_unique<session::StoryAdapter>(session::StoryAdapterDesc{.files = &packs.files()});
  auto battle = std::make_unique<session::BattleAdapter>(
      session::BattleAdapterDesc{.files = &packs.files(),
                                 .digimon = session::testing::battle_rig::madeUpDigimon(),
                                 .moves = battle_test::testMoveTable()});
  auto record = std::make_unique<session::CollectionRecord>();
  const session::TournamentAdapterDesc desc{.files = &packs.files(),
                                            .story = story.get(),
                                            .battle = battle.get(),
                                            .record = record.get()};
  auto tournament = std::make_unique<session::TournamentAdapter>(desc);
  Outlook made{.game = nullptr,
               .story = story.get(),
               .record = record.get(),
               .outlook = std::make_unique<session::TournamentOutlook>(desc, tournament->tables())};
  made.game = session::testing::newGameWith(
      packs, session::testing::systemsOf<session::SessionSystem>(
                 std::move(story), std::move(battle), std::move(record), std::move(tournament)));
  return made;
}

} // namespace

TEST_CASE("the calendar's cups: their days, and unknown, closed, open and won by the story") {
  const TestPacks packs{{"data/digimon.yaml", outlookDigimonTable},
                        {"data/stadium.yaml", StadiumTable},
                        {"data/tournaments.yaml", CupsTable},
                        {"script/dg/213.yaml", arenaCounter},
                        {"script/dg/102.yaml", beetleCounter}};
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
  const TestPacks packs{{"data/digimon.yaml", outlookDigimonTable},
                        {"data/stadium.yaml", StadiumTable},
                        {"data/tournaments.yaml", CupsTable},
                        {"script/dg/213.yaml", arenaCounter},
                        {"script/dg/102.yaml", beetleCounter}};
  const Outlook made = outlookOn(packs);

  // The arena's lists of cup 22 would have it open to another species.
  CHECK(made.cup(-1, 2).state == CupState::Unknown);
  made.set(RecruitTrigger + 0x1E);
  CHECK(made.cup(22, 2).state == CupState::Open);
  CHECK(made.cup(22, 2).admitsPartner);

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

TEST_CASE("the calendar's cups: without the counters' scripts, only the classes are named") {
  const TestPacks packs{{"data/digimon.yaml", outlookDigimonTable},
                        {"data/stadium.yaml", StadiumTable},
                        {"data/tournaments.yaml", CupsTable}};
  const Outlook made = outlookOn(packs);
  CHECK(made.cup(0, 0).state == CupState::Closed);
  CHECK_FALSE(made.cup(0, 0).admitsPartner);
  CHECK(made.cup(-1, 15).state == CupState::Unknown);
}
