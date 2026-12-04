#include <CommandId.hpp>
#include <CommandRouter.hpp>
#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/file_system.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/game/save/storage.hpp>
#include <dwe/localization/catalog.hpp>
#include <dwe/ui/ui.hpp>

#include <doctest/doctest.h>

#include <array>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <variant>

#include "TestUi.hpp"
#include "session_fixture.hpp"
#include "tournament/medals/AwardScreen.hpp"

namespace dwe::app {
namespace {

// The notice's routes, as the session adds them.
struct NoticeRouter {
  routing::CommandRouter router{contract::CommandNames};

  explicit NoticeRouter(AwardScreen& screen) { REQUIRE(screen.addRoutes(router).has_value()); }

  bool answer() {
    return router.route(
        {.name = std::string{contract::commandName(contract::CommandId::AwardNoticeOk)},
         .value = {}});
  }
};

// The game pack from the source tree with the award notice loaded, the original's sickness line in
// a made-up base pack, and their UI at 1280x720.
struct NoticeUi : test_ui::GamePackUi {
  NoticeUi()
      : GamePackUi({.language = "en",
                    .extra = {{.path = "packs/base/text/en/main.yaml",
                               .text = "partner_impl_is_sick.0000: \"is Sick!\"\n"}},
                    .testsPack = false}) {
    load(AwardNoticeDocument, "ui/award_notice/document");
  }

  [[nodiscard]] std::string text(std::string_view element) const {
    return ui->elementText(AwardNoticeDocument, element);
  }
};

// The next tick opens the sickness notice for Agumon.
void showsSickNotice(AwardScreen& screen, const NoticeUi& notice) {
  screen.tick();
  REQUIRE(screen.active());
  notice.ui->update();
  CHECK(notice.ui->isVisible(AwardNoticeDocument));
  CHECK(notice.text("name") == "Agumon ");
}

} // namespace

TEST_CASE("the partner falling sick opens the award box with its name and the sickness line") {
  // partner_impl.c: tickSicknessMechanics: tamerSetState(0x14), the name in TEXT_COLORS 10 and
  // "is Sick!" after it in 1, in the box of tamerTickAwardSomething, until confirmed.
  const session::testing::TestPacks packs;
  game::save::MemorySaveStorage storage;
  const auto session = session::testing::newGame(packs, &storage);
  NoticeUi notice;
  AwardScreen screen{nullptr, *session, *notice.ui, nullptr};

  screen.tick();
  CHECK_FALSE(screen.active());

  screen.noteSickness("Agumon");
  CHECK_FALSE(screen.active());
  showsSickNotice(screen, notice);
  CHECK(notice.text("text-1") == "is Sick!");
  CHECK(notice.ui->elementHasClass(AwardNoticeDocument, "name", "color-10"));
  CHECK(notice.ui->elementHasClass(AwardNoticeDocument, "line-1", "color-1"));
  CHECK(notice.ui->elementHasClass(AwardNoticeDocument, "line-2", "hidden"));

  NoticeRouter routes{screen};
  CHECK_FALSE(routes.router.route({.name = "other", .value = {}}));
  CHECK(routes.answer());
  CHECK_FALSE(screen.active());
  notice.ui->update();
  CHECK_FALSE(notice.ui->isVisible(AwardNoticeDocument));
  // Shown once: the next tick opens nothing.
  screen.tick();
  CHECK_FALSE(screen.active());
}

TEST_CASE("a co-op guest's battle puts the sickness notice away until the field goes on") {
  const session::testing::TestPacks packs;
  game::save::MemorySaveStorage storage;
  const auto session = session::testing::newGame(packs, &storage);
  NoticeUi notice;
  AwardScreen screen{nullptr, *session, *notice.ui, nullptr};
  screen.noteSickness("Agumon");
  screen.tick();
  REQUIRE(screen.active());

  screen.putAway();
  CHECK_FALSE(screen.active());
  notice.ui->update();
  CHECK_FALSE(notice.ui->isVisible(AwardNoticeDocument));

  showsSickNotice(screen, notice);
  CHECK(NoticeRouter{screen}.answer());
  screen.putAway();
  screen.tick();
  CHECK_FALSE(screen.active());
}

TEST_CASE("a co-op guest follows the host to another zone under the sickness notice") {
  const session::testing::TestPacks packs;
  game::save::MemorySaveStorage storage;
  const auto session = session::testing::newGame(packs, &storage);
  NoticeUi notice;
  AwardScreen screen{nullptr, *session, *notice.ui, nullptr};
  screen.noteSickness("Palmon");
  screen.tick();
  REQUIRE(screen.active());
  CHECK(screen.holdsField(false));
  CHECK(screen.active());

  CHECK_FALSE(screen.holdsField(true));
  CHECK_FALSE(screen.active());
  notice.ui->update();
  CHECK_FALSE(notice.ui->isVisible(AwardNoticeDocument));
  CHECK_FALSE(screen.holdsField(true));

  screen.tick();
  REQUIRE(screen.holdsField(false));
  notice.ui->update();
  CHECK(notice.ui->isVisible(AwardNoticeDocument));
  CHECK(notice.text("name") == "Palmon ");
  CHECK(NoticeRouter{screen}.answer());
  CHECK_FALSE(screen.holdsField(true));
  screen.tick();
  CHECK_FALSE(screen.active());
}

} // namespace dwe::app
