#include <ActionMap.hpp>
#include <InputKeys.hpp>
#include <InputState.hpp>
#include <LocalizationCatalog.hpp>
#include <PlatformEvents.hpp>
#include <Ui.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "SkinSwitchFixture.hpp"

namespace dwe::ui::skintest {

namespace {

// The happiness face the original skin draws now: the sprite named in the icon's decorator.
std::string happinessFace(const Ui& ui) {
  return ui.styleProperty("hud", "field-meter-0-label", "decorator");
}

void showFieldStatus(Ui& ui, double happiness, double area) {
  ui.setSetting("hud.shown", true);
  ui.setSetting("hud.meter.0.value", happiness);
  ui.setSetting("hud.meter.0.min", -100.0);
  ui.setSetting("hud.meter.0.max", 100.0);
  ui.setSetting("hud.meter.0.mood", std::string{happiness < 0.0 ? "low" : "high"});
  ui.setSetting("hud.partner.area", area);
  uitest::bumpFieldRevision(ui);
}

// The original skin's UI with the English texts, its animations on a clock the tests move.
struct ClockedOriginalUi {
  Content content;
  localization::Catalog texts = catalogIn(mountWithOriginalArt(content), "en");
  FakeClock clock;
  std::unique_ptr<Ui> ui = createClockedUi(*content.files, texts, clock);
};

// The original's pixels of a length in dp: the 4:3 screen of 320 x 240 is 3 dp a pixel.
float pixels(float dp) {
  return dp / 3.0F;
}

// The award and item notices of the original skin, with their rows of text.
struct Notice {
  std::string_view document;
  std::vector<std::string_view> rows;
};

// The notice's box, its rows of text and its confirm button where the original draws them.
void checkNoticeLayout(const Ui& ui, const Notice& notice) {
  const auto box = ui.elementRect(notice.document, "box");
  REQUIRE(box.has_value());
  CHECK(pixels(box->left - 160.0F) == doctest::Approx(30.0));
  CHECK(pixels(box->top) == doctest::Approx(162.0));
  CHECK(pixels(box->right - box->left) == doctest::Approx(262.0));
  CHECK(pixels(box->bottom - box->top) == doctest::Approx(59.0));
  // The box's look is the speech box's: the original's border, not the modern grey line.
  CHECK(ui.styleProperty(notice.document, "box", "decorator").contains("original-box"));
  // UI_BOX_COLORS 0, black, at half (createAnimatedUIBox color 0, feature 2).
  CHECK(ui.styleProperty(notice.document, "box", "background-color") == "#00000080");
  for (std::size_t row = 0; row < notice.rows.size(); ++row) {
    CAPTURE(row);
    const auto line = ui.elementRect(notice.document, notice.rows[row]);
    REQUIRE(line.has_value());
    CHECK(pixels(line->top) == doctest::Approx(165.0 + (12.0 * static_cast<double>(row))));
  }
  const auto icon = ui.elementRect(notice.document, "confirm-icon-frame-0");
  REQUIRE(icon.has_value());
  CHECK(pixels(icon->left - box->left) == doctest::Approx(239.0));
  CHECK(pixels(icon->top - box->top) == doctest::Approx(43.0));
  CHECK(pixels(icon->right - icon->left) == doctest::Approx(16.0));
  CHECK(pixels(icon->bottom - icon->top) == doctest::Approx(12.0));
  for (int drawing = 0; drawing < 3; ++drawing) {
    CHECK(ui.styleProperty(notice.document, std::format("confirm-icon-frame-{}", drawing),
                           "decorator")
              .contains(std::format("confirm-icon-{}", drawing)));
  }
}

// The confirm button's drawing shown after running the UI frame by frame up to `seconds`: the
// three are stacked and only one is opaque at a time.
int confirmDrawingAt(Ui& ui, FakeClock& clock, std::string_view document, double seconds) {
  advanceTo(ui, clock, seconds);
  int shown = -1;
  for (int drawing = 0; drawing < 3; ++drawing) {
    const std::string opacity =
        ui.styleProperty(document, std::format("confirm-icon-frame-{}", drawing), "opacity");
    if (!opacity.empty() && std::stof(opacity) > 0.5F) {
      CHECK(shown == -1);
      shown = drawing;
    }
  }
  return shown;
}

// The button's three drawings in turn, each for 4 of the field's 20 frames a second, twice over.
void checkConfirmAnimation(Ui& ui, FakeClock& clock, std::string_view document) {
  constexpr double Frame = 1.0 / 20.0;
  // The animation starts on the frame after the document shows.
  const double start = clock.now + Tick;
  for (int turn = 0; turn < 2; ++turn) {
    for (int drawing = 0; drawing < 3; ++drawing) {
      CAPTURE(turn);
      CAPTURE(drawing);
      const double at = start + Frame + (((turn * 3) + drawing) * 4 * Frame);
      CHECK(confirmDrawingAt(ui, clock, document, at) == drawing);
    }
  }
}

// The battle screen under the original skin, as the game shows it.
void showOriginalBattle(Ui& ui) {
  REQUIRE(ui.loadDocument("battle", idOf("ui/battle/document")));
  ui.setSetting("ui_skin", std::string{"original"});
  ui.show("battle", true);
}

} // namespace

TEST_CASE(
    "in an area the partner likes or dislikes, the original skin's face alternates once a second") {
  // partner_impl.c: renderStatusBars: while PLAYTIME_FRAMES % 10 < 5, 5 of the original's 20 frames
  // a second, the face is the one 11 pixels to the left (liked) or to the right (disliked); then
  // the usual one for 5 frames. Ours holds each for a second: the original's rhythm reads as a
  // flicker.
  constexpr double FlickerHalf = 1.0;
  constexpr double Inside = 0.1;
  ClockedOriginalUi original;
  FakeClock& clock = original.clock;
  Ui& ui = *original.ui;
  REQUIRE(ui.skin() == "original");
  REQUIRE(ui.loadDocument("hud", idOf("ui/hud/document")));
  ui.show("hud");
  ui.update();

  // The face after running the UI frame by frame, as the game does, up to `seconds`.
  const auto faceAt = [&](double seconds) {
    advanceTo(ui, clock, seconds);
    return happinessFace(ui);
  };
  struct Case {
    double happiness;
    double area;
    std::string_view shown;
    std::string_view usual;
  };
  for (const Case& area :
       {Case{.happiness = 10.0, .area = 1.0, .shown = "face-happy-liked", .usual = "face-happy"},
        Case{.happiness = -10.0, .area = 1.0, .shown = "face-sad-liked", .usual = "face-sad"},
        Case{.happiness = 10.0, .area = 2.0, .shown = "face-happy-disliked", .usual = "face-happy"},
        Case{.happiness = -10.0, .area = 2.0, .shown = "face-sad-disliked", .usual = "face-sad"}}) {
    CAPTURE(area.shown);
    const double start = clock.now + 1.0;
    static_cast<void>(faceAt(start));
    showFieldStatus(ui, area.happiness, area.area);
    // The animation starts on the frame after the script sets the class, a frame after `start`.
    CHECK(faceAt(start + Inside).contains(area.shown));
    const std::string usual = faceAt(start + FlickerHalf + Inside);
    CHECK(usual.contains(area.usual));
    CHECK_FALSE(usual.contains(area.shown));
    CHECK(faceAt(start + (2 * FlickerHalf) + Inside).contains(area.shown));
    CHECK_FALSE(faceAt(start + (3 * FlickerHalf) + Inside).contains(area.shown));
    // The script marks the status with the area; the skin swaps the face on that class.
    CHECK(ui.elementHasClass("hud", "field-status",
                             area.area == 1.0 ? "area-liked" : "area-disliked"));
    CHECK_FALSE(ui.elementHasClass("hud", "field-status",
                                   area.area == 1.0 ? "area-disliked" : "area-liked"));
  }

  // In an area it neither likes nor dislikes, the face holds still.
  const double start = clock.now + 1.0;
  static_cast<void>(faceAt(start));
  showFieldStatus(ui, 10.0, 0.0);
  CHECK_FALSE(ui.elementHasClass("hud", "field-status", "area-liked"));
  CHECK_FALSE(ui.elementHasClass("hud", "field-status", "area-disliked"));
  for (const double later : {Inside, FlickerHalf + Inside, (2 * FlickerHalf) + Inside}) {
    const std::string face = faceAt(start + later);
    CHECK(face.contains("face-happy"));
    CHECK_FALSE(face.contains("liked"));
  }
}

TEST_CASE(
    "the original skin's award and item notices are the original's box, rows and animated confirm button") {
  // tamer.c: the player's award and item pickup states open the box at (-130, 42) from the
  // screen's centre, 262 x 59 (x 30, y 162 of the 320 x 240 screen: 3 dp a pixel, the 4:3 screen
  // from x 160 of 1280); renderAwardSomethingTextbox and renderItemPickupTextbox copy the text
  // area's 12-pixel rows to y 45 from the centre (165) on, and script_textbox.c: renderUIBox draws
  // the confirm button, 16 x 12, at (239, 43) from the box's corner, one of three drawings for 4 of
  // the field's 20 frames a second. The button is the glyph of the device in use: the original's
  // own with its pad's family, the engine's drawing of the key with the keyboard.
  constexpr platform::GamepadId Pad = 3;
  ClockedOriginalUi original;
  Ui& ui = *original.ui;
  REQUIRE(ui.skin() == "original");
  ui.setSetting("award_notice.name", std::string{"Agumon"});
  ui.setSetting("award_notice.lines", std::string{"a,b,c"});
  ui.setSetting("field_item_notice.item", std::string{"Meat"});
  input::InputState input{input::defaultActionMap()};
  // A touch of a device makes it the one in use.
  const auto touch = [&](const platform::Event& event) {
    input.handle(event);
    ui.tick(input, Tick);
    input.endTick();
    ui.update();
  };
  input.handle(platform::GamepadConnected{
      .id = Pad, .family = platform::GamepadFamily::PlayStation, .name = "pad"});
  touch(platform::GamepadButtonChanged{
      .id = Pad, .button = platform::GamepadButton::LeftStick, .down = true});
  touch(platform::GamepadButtonChanged{
      .id = Pad, .button = platform::GamepadButton::LeftStick, .down = false});

  for (const Notice& notice :
       {Notice{.document = "award_notice", .rows = {"line-1", "line-2", "line-3"}},
        Notice{.document = "field_item_notice", .rows = {"item", "text"}}}) {
    CAPTURE(notice.document);
    REQUIRE(ui.loadDocument(notice.document, idOf(std::format("ui/{}/document", notice.document))));
    ui.show(notice.document);
    ui.update();
    checkNoticeLayout(ui, notice);
    checkConfirmAnimation(ui, original.clock, notice.document);
    ui.hide(notice.document);
  }

  // With the keyboard the button is the space bar's cap, in the same style and place: 17 pixels
  // wide, it grows to the left from the button's right side. It switches while the box is open.
  ui.show("award_notice");
  ui.update();
  touch(platform::KeyChanged{.key = input::keys::Q, .down = true, .repeat = false});
  touch(platform::KeyChanged{.key = input::keys::Q, .down = false, .repeat = false});
  const auto box = ui.elementRect("award_notice", "box");
  const auto cap = ui.elementRect("award_notice", "confirm-icon-frame-0");
  REQUIRE(box.has_value());
  REQUIRE(cap.has_value());
  CHECK(pixels(cap->right - box->left) == doctest::Approx(255.0));
  CHECK(pixels(cap->right - cap->left) == doctest::Approx(17.0));
  CHECK(ui.styleProperty("award_notice", "confirm-icon-frame-1", "decorator")
            .contains("glyph/classic/cap/@space/1"));

  // The modern skin draws its own badge with the key's name.
  REQUIRE(ui.setSkin("modern"));
  for (const std::string_view document : {"award_notice", "field_item_notice"}) {
    ui.show(document);
    ui.update();
    CHECK_FALSE(ui.drawnRectsOf(document, "confirm-icon").empty());
    CHECK(ui.elementText(document, "confirm-icon").contains("Space"));
    CHECK(ui.drawnRectsOf(document, "confirm-icon-frame-0").empty());
  }
}

TEST_CASE("the original skin's enemy HP bar fill is as wide as the HP left") {
  Content content;
  addOriginalArt(content);
  const SkinnedUi skinned{content, "en"};
  const auto& ui = skinned.ui;
  showOriginalBattle(*ui);
  double revision = 0.0;
  // One bar as packages/screens publishes it: enemy 1, its anchor, the corner, the fill's width in
  // the original's pixels, its red and green tint (BTL_renderEnemyHPBars) and the HP.
  const auto publish = [&](int fill, int red, int green, int hp) {
    ui->setSetting("battle.hp_bars",
                   std::format("1 50.0 40.0 20 -26 {} {} {} {} ", fill, red, green, hp));
    revision += 1.0;
    ui->setSetting("battle.hp_bars.revision", revision);
    ui->update();
  };
  const auto dp = [&](std::string_view id, std::string_view property) {
    return std::stod(ui->styleProperty("battle", id, property));
  };
  // Where the gradients the fill is drawn with end, in dp (3 a pixel): the fill's box does not
  // clip them, so they must stop at the HP left themselves.
  const auto drawnEnd = [&] {
    double end = 0.0;
    for (int segment = 0; segment < 3; ++segment) {
      const std::string id = std::format("hb-1-s{}", segment);
      if (!ui->elementHasClass("battle", id, "hidden")) {
        end = std::max(end, dp(id, "left") + dp(id, "width"));
      }
    }
    return end;
  };

  // The skin's short frame (layout hp_bar: short) draws the original's 50 pixels in 45.
  publish(50, 128, 255, 400);
  CHECK(drawnEnd() == doctest::Approx(135.0));
  // 250 HP of 400: 31 pixels of 50, yellower.
  publish(31, 196, 255, 250);
  CHECK(drawnEnd() == doctest::Approx(83.7));
  CHECK(dp("hb-1-fill", "width") == doctest::Approx(83.7));
  // 87 of 400: 10 pixels of 50, orange; the green channel's saturation lies past them.
  publish(10, 255, 192, 87);
  CHECK(drawnEnd() == doctest::Approx(27.0));
  // Nothing left: no gradient shows.
  publish(0, 255, 128, 0);
  for (int segment = 0; segment < 3; ++segment) {
    CHECK(ui->elementHasClass("battle", std::format("hb-1-s{}", segment), "hidden"));
  }
}

TEST_CASE("the original skin's enemy HP bar stays its own with the enemy life bars option on") {
  Content content;
  addOriginalArt(content);
  const SkinnedUi skinned{content, "en"};
  const auto& ui = skinned.ui;
  showOriginalBattle(*ui);
  ui->setSetting("battle.hp_bars", std::string{"1 50.0 40.0 20 -26 50 128 255 400 "});
  ui->setSetting("battle.hp_bars.revision", 1.0);
  ui->update();
  // The look of the bar without the option: the original's green outline, its leader line and the
  // digits' width.
  const auto look = [&] {
    return std::vector<std::string>{
        ui->styleProperty("battle", "hb-1-frame", "border-top-color"),
        ui->styleProperty("battle", "hb-1-frame", "border-top-left-radius"),
        ui->styleProperty("battle", "hb-1-line", "display"),
        ui->styleProperty("battle", "hb-1-fill", "background-color"),
        ui->styleProperty("battle", "hd-1-0", "width")};
  };
  const std::vector<std::string> own = look();
  REQUIRE_FALSE(ui->elementHasClass("battle", "hp-bars", "always"));
  CHECK(own[2] != "none");

  // The modern skin's compact bar, which the original extends, must not show through.
  ui->setSetting("battle.hp_bars.always", true);
  ui->update();
  REQUIRE(ui->elementHasClass("battle", "hp-bars", "always"));
  CHECK(look() == own);
}

} // namespace dwe::ui::skintest
