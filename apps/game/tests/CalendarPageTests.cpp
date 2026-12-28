#include <CollectionRecord.hpp>
#include <DigimonTable.hpp>
#include <FileSystem.hpp>
#include <GameSession.hpp>
#include <TournamentAdapter.hpp>
#include <TournamentRegistration.hpp>
#include <Ui.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <string_view>

#include "BattleAdapterRig.hpp"
#include "GamePackUi.hpp"
#include "OutlookRig.hpp"
#include "calendar/CalendarPage.hpp"
#include "session_fixture.hpp"

namespace {

using namespace dwe::session::testing::outlook_rig;
using dwe::app::CalendarPage;
using dwe::session::testing::TestPacks;

// An empty page in the calendar's place, over the game's.
void addEmptyCalendar(dwe::assets::MemoryFileSystem& memory) {
  memory.addFile("packs/tests/pack.yaml", "id: tests\nversion: 0.1.0\nlayer: base\npriority: 2\n");
  memory.addFile("packs/tests/ui/calendar/document.rml", "<rml><head></head><body></body></rml>");
}

struct Published {
  dwe::app::test::GamePackUi pack{"en", &addEmptyCalendar, "packs/tests"};
  TestPacks packs = outlookPacks();
  Outlook game = outlookOn(packs);
  dwe::assets::DigimonTable species = dwe::session::testing::battle_rig::madeUpDigimon();
  CalendarPage page{{.session = game.game.get(),
                     .ui = pack.ui.get(),
                     .tournament = game.tournament,
                     .species = &species}};

  Published() { pack.load(dwe::app::CalendarDocument, "ui/calendar/document"); }

  [[nodiscard]] std::string text(std::string_view name) const {
    return std::get<std::string>(pack.ui->setting(name));
  }
  [[nodiscard]] double number(std::string_view name) const {
    return std::get<double>(pack.ui->setting(name));
  }
  [[nodiscard]] double revision() const { return number("calendar.revision"); }
};

} // namespace

TEST_CASE("the calendar's page publishes its cups when it opens and when the entry changes") {
  Published made;
  made.page.update();
  CHECK(std::holds_alternative<std::monostate>(made.pack.ui->setting("calendar.revision")));

  made.pack.ui->show(dwe::app::CalendarDocument, true);
  made.page.update();
  CHECK(made.revision() == 1);
  CHECK(made.number("calendar.days") == 30);
  CHECK(made.number("calendar.cups") == static_cast<double>(made.game.cups().size()));
  CHECK(made.text("calendar.day.2.cups").contains(','));
  CHECK(made.number("calendar.signed") == -1);

  made.page.update();
  CHECK(made.revision() == 1);

  auto& registration = made.game.tournament->registration();
  REQUIRE(registration.chooseCup(0).has_value());
  REQUIRE(registration.enter(*made.game.game, 1).has_value());
  made.page.update();
  CHECK(made.revision() == 2);
  CHECK(made.number("calendar.signed_day") == made.game.game->clock().time().day + 2);
  const auto row = static_cast<std::int32_t>(made.number("calendar.signed"));
  REQUIRE(row >= 0);
  CHECK(made.number("calendar.cup." + std::to_string(row) + ".index") == 0);

  // Missed yesterday: the registration lasts until the notice, the page tells of none.
  constexpr std::int32_t DayVariable = 2;
  constexpr std::int32_t Year = 30;
  const std::int32_t yesterday = (made.game.game->clock().time().day + Year - 1) % Year;
  REQUIRE(made.game.story->state().setVariable(DayVariable, yesterday).has_value());
  made.page.update();
  CHECK(registration.entry(Year).has_value());
  CHECK(made.number("calendar.signed") == -1);
}
