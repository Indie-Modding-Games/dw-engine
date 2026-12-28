// The button glyphs in the game pack's documents (docs/architecture/ui.md, «Button glyphs»):
// the story box's texts and its waiting button follow the device in use.

#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ShippedLanguages.hpp"
#include "game_pack_fixture.hpp"

namespace dwe::ui {
namespace {

using fixture::Screen;

// A speech box with one row of the original's text, waiting for the player.
void publishWaitingRow(Ui& ui, std::string_view text) {
  ui.setSetting("story_textbox.open", true);
  ui.setSetting("story_textbox.kind", std::string{"speech"});
  ui.setSetting("story_textbox.opening", 1.0);
  ui.setSetting("story_textbox.prompt", true);
  ui.setSetting("story_textbox.row_count", 1.0);
  ui.setSetting("story_textbox.row.0.runs", 2.0);
  ui.setSetting("story_textbox.row.0.run.0.text", std::string{text});
  ui.setSetting("story_textbox.row.0.run.0.color", 6.0);
  ui.setSetting("story_textbox.row.0.run.1.text", std::string{"to match."});
  ui.setSetting("story_textbox.row.0.run.1.color", 1.0);
  ui.setSetting("story_textbox.revision", 1.0);
}

// Plugs in a gamepad of a family (one per family) and touches it.
void touchPad(Screen& screen, platform::GamepadFamily family) {
  const auto Pad = static_cast<platform::GamepadId>(10 + static_cast<int>(family));
  screen.input.handle(platform::GamepadConnected{.id = Pad, .family = family, .name = "pad"});
  screen.input.handle(platform::GamepadButtonChanged{
      .id = Pad, .button = platform::GamepadButton::LeftStick, .down = true});
  screen.frames(1);
  screen.input.handle(platform::GamepadButtonChanged{
      .id = Pad, .button = platform::GamepadButton::LeftStick, .down = false});
  screen.frames(2);
}

} // namespace

TEST_CASE("the story box's button characters and its waiting button follow the device in use") {
  for (const std::string_view skin : {"original", "modern"}) {
    CAPTURE(skin);
    Screen screen{"story_textbox"};
    screen.skin(skin);
    screen.ui->show("story_textbox");
    // "Use △ " is the original's slot game help: △ is the cross's cell of its font.
    publishWaitingRow(*screen.ui, "Use \xE2\x96\xB3 ");
    screen.frames();

    // The keyboard: confirm's key, the space bar.
    std::string run = screen.ui->elementText("story_textbox", "row-0-run-0");
    CHECK(run.contains(R"(class="key glyph glyph-key")"));
    CHECK(run.contains(">Space<"));
    CHECK_FALSE(run.contains("\xE2\x96\xB3"));
    CHECK(screen.ui->elementHasClass("story_textbox", "prompt", "glyph-key"));
    CHECK_FALSE(screen.ui->drawnRectsOf("story_textbox", "prompt").empty());

    // The original's pad: the cross, as the original font's character (classic) or the drawn
    // shape (modern).
    touchPad(screen, platform::GamepadFamily::PlayStation);
    run = screen.ui->elementText("story_textbox", "row-0-run-0");
    CHECK(run.contains("shape-cross"));
    CHECK(run.contains("glyph-art"));
    CHECK(screen.ui->elementHasClass("story_textbox", "prompt", "shape-cross"));

    // A family with letters, live: A.
    touchPad(screen, platform::GamepadFamily::Xbox);
    run = screen.ui->elementText("story_textbox", "row-0-run-0");
    CHECK(run.contains(R"(glyph-label">A<)"));
    CHECK(screen.ui->elementHasClass("story_textbox", "prompt", "family-letters"));
    CHECK_FALSE(screen.ui->elementHasClass("story_textbox", "prompt", "shape-cross"));
  }
}

TEST_CASE("the story box takes each skin's own look, the modern one its slate panel") {
  for (const std::string_view skin : {"modern", "original", "ribbon", "pixel", "devvago"}) {
    CAPTURE(skin);
    Screen screen{"story_textbox"};
    screen.skin(skin);
    screen.ui->show("story_textbox");
    publishWaitingRow(*screen.ui, "Hello ");
    screen.frames();
    const bool modern = skin == "modern";
    CHECK(screen.ui->elementHasClass("story_textbox", "box", "skin-original") == !modern);
    CHECK((screen.ui->styleProperty("story_textbox", "box", "border-top-left-radius") == "12dp") ==
          modern);
  }
}

TEST_CASE("the menus' prompts and hints name the device's control as glyphs") {
  Screen screen{"pause_box"};
  screen.ui->show("pause_box");
  screen.frames();
  // On the keyboard `settings` is the `Escape` key (docs/architecture/controls.md): the hint
  // names its key.
  CHECK(screen.ui->elementText("pause_box", "hint").contains(">Esc<"));
  touchPad(screen, platform::GamepadFamily::Generic);
  // A gamepad the game does not know: its Back button by name.
  CHECK(screen.ui->elementText("pause_box", "hint").contains("glyph-button"));
}

TEST_CASE(
    "the pause box always names the key that goes on, and the options' only where they open") {
  Screen screen{"pause_box"};
  screen.ui->show("pause_box", false, {{"options", false}});
  screen.frames();
  CHECK(screen.ui->elementText("pause_box", "hint-resume").contains(">P<"));
  CHECK_FALSE(screen.ui->elementText("pause_box", "hint").contains(">Esc<"));
  touchPad(screen, platform::GamepadFamily::Generic);
  CHECK(screen.ui->elementText("pause_box", "hint-resume").contains("glyph-button"));
  CHECK(screen.ui->elementHasClass("pause_box", "hint-options", "hidden"));

  screen.ui->hide("pause_box");
  screen.ui->show("pause_box", false, {{"options", true}});
  screen.frames();
  CHECK_FALSE(screen.ui->elementHasClass("pause_box", "hint-options", "hidden"));
}

TEST_CASE("the pause box's hint is centred on it and fits with every language, skin and pad") {
  using platform::GamepadFamily;
  constexpr std::array<std::string_view, 5> Skins{"original", "ribbon", "modern", "pixel",
                                                  "devvago"};
  for (const std::string_view language : testlang::ShippedLanguages) {
    Screen screen{"pause_box", language};
    for (const std::optional<GamepadFamily> family :
         {std::optional<GamepadFamily>{}, std::optional{GamepadFamily::Generic},
          std::optional{GamepadFamily::Xbox}, std::optional{GamepadFamily::PlayStation},
          std::optional{GamepadFamily::Nintendo}, std::optional{GamepadFamily::Steam}}) {
      if (family) {
        touchPad(screen, *family);
      }
      for (const std::string_view skin : Skins) {
        CAPTURE(language);
        CAPTURE(skin);
        CAPTURE(family.has_value() ? static_cast<int>(*family) : -1);
        screen.skin(skin);
        screen.ui->show("pause_box");
        screen.frames(4);
        const auto box = screen.ui->elementDrawnRect("pause_box", "box");
        const auto row = screen.ui->elementDrawnRect("pause_box", "hint-row");
        REQUIRE(box.has_value());
        REQUIRE(row.has_value());
        CHECK(row->right - row->left > 0.0F);
        CHECK(std::abs((row->left + row->right) - (box->left + box->right)) / 2.0F <= 2.0F);
        CHECK(row->left >= 0.0F);
        CHECK(row->right <= 1280.0F);
        std::vector<Ui::TextOverflow> found = screen.ui->overflowingTexts();
        std::erase_if(found, [](const Ui::TextOverflow& overflow) {
          return overflow.document != "pause_box" || !overflow.element.contains("hint");
        });
        for (const Ui::TextOverflow& overflow : found) {
          MESSAGE(overflow.element << " '" << overflow.text << "' " << overflow.box);
        }
        CHECK(found.empty());
        screen.ui->hide("pause_box");
        screen.frames(1);
      }
    }
  }
}

} // namespace dwe::ui
