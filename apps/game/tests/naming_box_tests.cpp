#include <ActionMap.hpp>
#include <AssetId.hpp>
#include <FileSystem.hpp>
#include <InputKeys.hpp>
#include <InputState.hpp>
#include <LocalizationCatalog.hpp>
#include <PlatformEvents.hpp>
#include <Ui.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <variant>

#include "GamePackUi.hpp"
#include "flow/options/NamingBox.hpp"

namespace dwe::app {
namespace {

struct NamingUi : dwe::app::test::GamePackUi {
  explicit NamingUi(std::string_view language) : GamePackUi{language} {
    load(NamingBoxDocument, "ui/naming_box/document");
  }

  [[nodiscard]] std::string text(std::string_view setting) const {
    const ui::UiValue value = ui->setting(setting);
    const std::string* found = std::get_if<std::string>(&value);
    return found != nullptr ? *found : std::string{};
  }

  [[nodiscard]] double number(std::string_view setting) const {
    const ui::UiValue value = ui->setting(setting);
    const double* found = std::get_if<double>(&value);
    return found != nullptr ? *found : -1.0;
  }
};

NamingRules rules() {
  NamingRules naming{.length = 6,
                     .columns = 5,
                     .rows = {"ABCDE", "abcde"},
                     .rowsPage = "naming.page.latin",
                     .pages = {},
                     .typedBeyondPages = {"zh", "ja", "ko"},
                     .fullDeleteTakesTwo = false,
                     .repeatDelayFrames = 6,
                     .repeatFrames = 2,
                     .frameTicks = 1};
  naming.pages["ru"] = {NamingPage{.name = "naming.page.cyrillic", .rows = {"АБВГЁ", "абвгё"}}};
  naming.pages["ko"] = {
      NamingPage{.name = "naming.page.hangul", .rows = {"ㄱㄴㄷㄹㅎ", "ㅏㅓㅗㅡㅣ"}}};
  naming.pages["de"] = {
      NamingPage{.name = "naming.page.latin_de", .rows = {"ÄÖÜ  ", "äöüß "}, .afterRows = true}};
  return naming;
}

bool tick(NamingBox& box, platform::KeyCode key = 0) {
  input::InputState input{input::defaultActionMap()};
  if (key != 0) {
    input.handle(platform::KeyChanged{.key = key, .down = true, .repeat = false});
  }
  return box.press(input);
}

} // namespace

TEST_CASE(
    "a language with an alphabet of its own shows its page first and the page keys turn to the Latin one") {
  // Only one UI may exist at a time.
  {
    const NamingUi russian{"ru"};
    NamingBox box{*russian.ui, rules(), {}};
    box.open(NameTarget::Tamer, "");
    CHECK(russian.number("naming_box.pages") == 2.0);
    CHECK(russian.text("naming_box.page_name") == "naming.page.cyrillic");
    CHECK(russian.text("naming_box.cell.0.0") == "А");
    CHECK(russian.text("naming_box.cell.0.5") == "а");

    tick(box, input::keys::E); // tab_next
    CHECK(russian.text("naming_box.page_name") == "naming.page.latin");
    CHECK(russian.text("naming_box.cell.0.0") == "A");
    tick(box, input::keys::E);
    CHECK(russian.text("naming_box.cell.0.0") == "А");

    box.type("ЁжA", false);
    tick(box);
    CHECK(box.name() == "ЁA");
  }
  const NamingUi english{"en"};
  NamingBox latin{*english.ui, rules(), {}};
  latin.open(NameTarget::Tamer, "");
  CHECK(english.number("naming_box.pages") == 1.0);
  latin.type("ЁA", false);
  tick(latin);
  CHECK(latin.name() == "A");
}

TEST_CASE("a page of accented letters comes after the Latin one and its letters can be typed") {
  const NamingUi german{"de"};
  NamingBox box{*german.ui, rules(), {}};
  box.open(NameTarget::Tamer, "");
  CHECK(german.number("naming_box.pages") == 2.0);
  CHECK(german.text("naming_box.page_name") == "naming.page.latin");
  tick(box, input::keys::E);
  CHECK(german.text("naming_box.page_name") == "naming.page.latin_de");
  CHECK(german.text("naming_box.cell.0.0") == "Ä");
  CHECK(german.text("naming_box.cell.0.5") == "ä");
  box.type("Bäüß", false);
  tick(box);
  CHECK(box.name() == "Bäüß");
}

TEST_CASE("OK with no name keeps the partner unnamed only with the optional partner name") {
  const NamingUi english{"en"};
  NamingBox box{*english.ui, rules(), {}};
  box.open(NameTarget::Partner, "");
  CHECK(box.ask({.text = {}, .erase = false, .accept = true}));
  CHECK_FALSE(tick(box));

  box.choose({.longNames = false, .optionalPartnerName = true});
  box.open(NameTarget::Tamer, "");
  CHECK(box.ask({.text = {}, .erase = false, .accept = true}));
  CHECK_FALSE(tick(box));

  box.open(NameTarget::Partner, "");
  CHECK(box.ask({.text = {}, .erase = false, .accept = true}));
  CHECK(tick(box));
  CHECK(box.name().empty());
}

TEST_CASE(
    "Korean letters written in the naming box join into syllables and an erase takes them apart") {
  const NamingUi korean{"ko"};
  NamingBox box{*korean.ui, rules(), {}};
  box.open(NameTarget::Partner, "");
  CHECK(korean.text("naming_box.cell.0.0") == "ㄱ");
  box.type("ㅎㅏㄴㄱㅡㄹ", false);
  tick(box);
  CHECK(box.name() == "한글");
  tick(box, input::keys::Backspace); // cancel
  CHECK(box.name() == "한그");
  tick(box, input::keys::Backspace);
  CHECK(box.name() == "한ㄱ");
  box.type("늘", false);
  tick(box);
  CHECK(box.name() == "한ㄱ늘");
}

TEST_CASE("the letters' cursor moves with the pad's cross") {
  const NamingUi english{"en"};
  NamingBox box{*english.ui, rules(), {}};
  box.open(NameTarget::Tamer, "");
  const double column = english.number("naming_box.cursor_column");
  input::InputState pad{input::defaultActionMap()};
  pad.handle(
      platform::GamepadConnected{.id = 1, .family = platform::GamepadFamily::Xbox, .name = "pad"});
  pad.handle(platform::GamepadButtonChanged{
      .id = 1, .button = platform::GamepadButton::DpadRight, .down = true});
  box.press(pad);
  CHECK(english.number("naming_box.cursor_column") == column + 1);
}

TEST_CASE(
    "an input method's characters are taken where the language types them and the fonts draw them") {
  {
    const NamingUi japanese{"ja"};
    NamingBox box{*japanese.ui, rules(), {}};
    box.open(NameTarget::Tamer, "");
    box.type("ゆう樹", false);
    tick(box);
    CHECK(box.name() == "ゆう樹");
  }
  const NamingUi english{"en"};
  NamingBox latin{*english.ui, rules(), {}};
  latin.open(NameTarget::Tamer, "");
  latin.type("ゆう樹A", false);
  tick(latin);
  CHECK(latin.name() == "A");
}

} // namespace dwe::app
