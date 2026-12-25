#include <ModeCatalog.hpp>

#include <doctest/doctest.h>

#include <string_view>

#include "GamePackUi.hpp"
#include "common.hpp"
#include "flow/title/TitleDocuments.hpp"
#include "flow/title/TitleMenu.hpp"
#include "flow/title/TitleSlots.hpp"
#include "options.hpp"

namespace dwe::app {

TEST_CASE("the title's menu is on top until another of the title's screens covers it") {
  const test::GamePackUi game{"en"};
  game.load(MainMenuDocument, "ui/main_menu/document");
  game.load(SaveSlotsDocument, "ui/save_slots/document");
  game.load(DialogDocument, "ui/dialog/document");
  const Options options;
  const game::modes::ModeCatalog modes{{}};
  TitleSlots slots{*game.files, options, false, *game.ui, modes};
  TitleMenu menu{*game.ui, slots};
  CHECK_FALSE(menu.onTop());
  menu.show(false);
  CHECK(menu.onTop());
  for (const std::string_view over : {SaveSlotsDocument, DialogDocument}) {
    CAPTURE(over);
    game.ui->show(over, true);
    CHECK_FALSE(menu.onTop());
    game.ui->hide(over);
    CHECK(menu.onTop());
  }
  menu.setLanding(ui::UiValue{true});
  CHECK_FALSE(menu.onTop());
}

} // namespace dwe::app
