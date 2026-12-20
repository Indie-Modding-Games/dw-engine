#include <ActionMap.hpp>
#include <InputState.hpp>
#include <Ui.hpp>

#include <doctest/doctest.h>

#include <string>
#include <string_view>

#include "GamePackUi.hpp"
#include "care/field/CareHint.hpp"
#include "care/field/CareHud.hpp"

namespace dwe::app {

namespace {

struct CareHudUi : test::GamePackUi {
  CareHudUi() : GamePackUi{"en"} {
    load(CareHudDocument, "ui/care_hud/document");
    ui->setSetting("poop_care.on", true);
    ui->setSetting("poop_care.kit", true);
    ui->setSetting("poop_care.capacity", 5.0);
    ui->setSetting("poop_care.bag", 0.0);
    ui->setSetting("poop_care.prompt", std::string{});
    ui->setSetting("hud.shown", true);
    ui->show(CareHudDocument, false);
    ui->update();
  }

  void hint(std::string_view kind) const {
    ui->setSetting("poop_care.hint", std::string{kind});
    ui->setSetting("poop_care.hint_x", 0.5);
    ui->setSetting("poop_care.hint_y", 0.6);
    ui->setSetting("poop_care.hint_angle", 45.0);
    ui->update();
  }
};

} // namespace

TEST_CASE("the hint points at a pile while the bag has room, else at a bin while it holds any") {
  CHECK(careHintKind({.held = 0, .capacity = 5}, true, true) == "pile");
  CHECK(careHintKind({.held = 5, .capacity = 5}, true, true) == "bin");
  CHECK(careHintKind({.held = 2, .capacity = 5}, false, true) == "bin");
  CHECK(careHintKind({.held = 0, .capacity = 5}, false, true).empty());
  CHECK(careHintKind({.held = 5, .capacity = 5}, true, false).empty());
}

TEST_CASE("the care HUD's arrow shows toward a pile, turns to a bin and goes with no hint") {
  const CareHudUi hud;
  hud.hint("pile");
  CHECK(hud.ui->elementShown(CareHudDocument, "hint"));
  CHECK_FALSE(hud.ui->elementHasClass(CareHudDocument, "hint", "to-bin"));
  hud.hint("bin");
  CHECK(hud.ui->elementShown(CareHudDocument, "hint"));
  CHECK(hud.ui->elementHasClass(CareHudDocument, "hint", "to-bin"));
  hud.hint("");
  CHECK_FALSE(hud.ui->elementShown(CareHudDocument, "hint"));
}

TEST_CASE("the bag pops for a moment when a pile goes in") {
  const CareHudUi hud;
  hud.ui->setSetting("poop_care.prompt", std::string{"scoop"});
  hud.ui->update();
  CHECK_FALSE(hud.ui->elementHasClass(CareHudDocument, "carer", "pop"));
  hud.ui->setSetting("poop_care.bag", 1.0);
  hud.ui->update();
  CHECK(hud.ui->elementHasClass(CareHudDocument, "carer", "pop"));
  const input::InputState input{input::defaultActionMap()};
  hud.ui->tick(input, 0.5);
  CHECK_FALSE(hud.ui->elementHasClass(CareHudDocument, "carer", "pop"));
}

TEST_CASE("the carer box hides while a message or a medal notice stops the field") {
  const CareHudUi hud;
  hud.ui->setSetting("poop_care.prompt", std::string{"scoop"});
  hud.ui->update();
  CHECK(hud.ui->elementShown(CareHudDocument, "carer"));
  hud.ui->setSetting("hud.shown", false);
  hud.ui->update();
  CHECK_FALSE(hud.ui->elementShown(CareHudDocument, "carer"));
  hud.ui->setSetting("hud.shown", true);
  hud.ui->update();
  CHECK(hud.ui->elementShown(CareHudDocument, "carer"));
}

} // namespace dwe::app
