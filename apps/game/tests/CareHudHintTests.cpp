#include <ActionMap.hpp>
#include <InputState.hpp>
#include <Ui.hpp>

#include <doctest/doctest.h>
#include <glm/vec2.hpp>

#include <array>
#include <string>
#include <string_view>

#include "GamePackUi.hpp"
#include "care/field/CareHint.hpp"
#include "care/field/CareHud.hpp"
#include "care/field/CareTarget.hpp"
#include "care/field/CareToasts.hpp"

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

TEST_CASE("the prompt hangs over the top of what it is for and hides with the field's prompts") {
  const std::array top{glm::vec2{0.4F, 0.5F}, glm::vec2{0.5F, 0.5F}, glm::vec2{0.38F, 0.55F},
                       glm::vec2{0.52F, 0.55F}};
  CHECK(overPoints(top).x == doctest::Approx(0.45F));
  CHECK(overPoints(top).y == doctest::Approx(0.5F));

  const CareHudUi hud;
  hud.ui->setSetting("poop_care.prompt", std::string{"throw"});
  hud.ui->setSetting("poop_care.prompt_x", 0.45);
  hud.ui->setSetting("poop_care.prompt_y", 0.5);
  hud.ui->update();
  CHECK(hud.ui->elementShown(CareHudDocument, "prompt"));
  CHECK(hud.ui->elementHasClass(CareHudDocument, "prompt", "at-pile"));
  hud.ui->setSetting("poop_care.prompt", CareMarks{}.prompt);
  hud.ui->update();
  CHECK_FALSE(hud.ui->elementShown(CareHudDocument, "prompt"));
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

TEST_CASE("a care notice hides under a screen with its time stopped and comes back after it") {
  const CareHudUi hud;
  const auto shown = [&hud] {
    hud.ui->update();
    return hud.ui->elementShown(CareHudDocument, "toast");
  };
  CareToasts toasts{*hud.ui};
  toasts.push({.key = "poop_care.notice.bag_full"});
  toasts.publish();
  CHECK(shown());
  toasts.setCovered(true);
  toasts.tick(60.0);
  CHECK_FALSE(shown());
  toasts.push({.key = "poop_care.notice.bag_full"});
  toasts.publish();
  CHECK_FALSE(shown());
  toasts.setCovered(false);
  CHECK(shown());
  toasts.tick(60.0);
  CHECK(shown());
  toasts.tick(60.0);
  CHECK_FALSE(shown());
}

} // namespace dwe::app
