// The game pack's HUD in both looks: what it writes stays inside the boxes drawn round it
// (Ui::overflowingTexts, docs/modules/engine/ui.md).

#include <DpScale.hpp>
#include <Ui.hpp>
#include <UiMinimap.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "ScreenChecks.hpp"
#include "game_pack_fixture.hpp"

namespace dwe::ui {
namespace {

using fixture::checkInside;
using fixture::Screen;

struct HudWindow {
  int width = 0;
  int height = 0;
  float scale = 1.0F;
};

// 4:3, 16:10, 16:9 and wider at the default UI scale, 130 % and larger, and a small window at the
// largest.
constexpr std::array HudWindows{
    HudWindow{.width = 1024, .height = 768, .scale = 1.0F},
    HudWindow{.width = 1280, .height = 720, .scale = 1.0F},
    HudWindow{.width = 1280, .height = 720, .scale = 1.3F},
    HudWindow{.width = 1680, .height = 1050, .scale = 1.3F},
    HudWindow{.width = 2560, .height = 1080, .scale = 1.3F},
    HudWindow{.width = 1024, .height = 768, .scale = 1.5F},
    HudWindow{.width = 1280, .height = 720, .scale = 2.0F},
    HudWindow{.width = 800, .height = 600, .scale = 2.0F},
};

void bump(Ui& ui, std::string_view revision) {
  const UiValue current = ui.setting(revision);
  const double* count = std::get_if<double>(&current);
  ui.setSetting(revision, (count == nullptr ? 0.0 : *count) + 1.0);
}

// The partner on the screen at x percent of the window's width, with `needs` of its six needs
// (hunger, sleep, toilet, tiredness, injury, sickness), ranked in that order.
void publishPartner(Ui& ui, double x, int needs) {
  ui.setSetting("hud.partner.visible", true);
  ui.setSetting("hud.partner.x", x);
  ui.setSetting("hud.partner.y", 45.0);
  bump(ui, "hud.partner.revision");
  for (int index = 0; index < 6; ++index) {
    ui.setSetting(std::format("hud.need.{}.active", index), index < needs);
    ui.setSetting(std::format("hud.need.{}.urgency", index),
                  static_cast<double>(index < needs ? index + 1 : 0));
  }
  bump(ui, "hud.revision");
  ui.update();
}

struct FiveNeeds {
  std::string_view skin;
  std::string_view style;
  HudWindow window;
  double x = 0.0;
};

// The HUD in a skin, a need bubble style and a window, with the partner at x percent of its width
// and five needs, past the bubble's growth (its first 10 frames at 20 a second).
void showFiveNeeds(Screen& screen, const FiveNeeds& shown) {
  screen.skin(shown.skin);
  screen.ui->setSetting("need_bubble_style", std::string{shown.style});
  screen.ui->resize(shown.window.width, shown.window.height);
  screen.ui->setScale(shown.window.scale);
  screen.ui->show("hud");
  publishPartner(*screen.ui, shown.x, 5);
  screen.frames(40);
}

} // namespace

TEST_CASE("the stacked need bubble keeps five needs apart inside the window at every UI scale") {
  // An engine improvement (need_bubble_stack): one balloon with up to five needs, moved in from a
  // side of the window it would cross. The original look rings each need in two rows (layout
  // bubbles: rings), the pixel one lines them up in one pill (bubbles: capsule); the modern one
  // shows the needs on its panel instead.
  struct Look {
    std::string_view skin;
    float width;
    bool row;
  };
  for (const Look look : {Look{"original", 210.0F, false}, Look{"pixel", 360.0F, true}}) {
    for (const HudWindow& window : HudWindows) {
      for (const double x : {1.0, 50.0, 99.0}) {
        CAPTURE(look.skin);
        CAPTURE(window.width);
        CAPTURE(window.height);
        CAPTURE(window.scale);
        CAPTURE(x);
        Screen screen{"hud", "en"};
        showFiveNeeds(screen, {.skin = look.skin, .style = "classic", .window = window, .x = x});
        REQUIRE(screen.ui->elementHasClass("hud", "field-partner-bubble", "stack-5"));
        const auto bubble = screen.ui->elementDrawnRect("hud", "field-partner-bubble");
        REQUIRE(bubble.has_value());
        checkInside(*bubble, {.left = 0.0F,
                              .top = 0.0F,
                              .right = static_cast<float>(window.width),
                              .bottom = static_cast<float>(window.height)});
        // The five icons each in their own place inside the balloon, left to right in the pill.
        std::vector<Ui::Rect> icons;
        for (int icon = 0; icon < 5; ++icon) {
          CAPTURE(icon);
          const auto drawn =
              screen.ui->elementDrawnRect("hud", std::format("field-partner-bubble-icon-{}", icon));
          REQUIRE(drawn.has_value());
          CHECK(drawn->right - drawn->left > 0.0F);
          checkInside(*drawn, *bubble);
          // Each icon's picture is a square as wide as its box: their centres stand that far apart.
          const float size = drawn->right - drawn->left;
          for (const auto& other : icons) {
            const float dx =
                std::abs((drawn->left + drawn->right) - (other.left + other.right)) / 2.0F;
            const float dy =
                std::abs((drawn->top + drawn->bottom) - (other.top + other.bottom)) / 2.0F;
            CHECK(std::max(dx, dy) >= size - 0.5F);
          }
          if (look.row && !icons.empty()) {
            CHECK(drawn->left >= icons.back().right - 0.5F);
          }
          icons.push_back(*drawn);
        }
        // The pill: five icons' room, 6 pixels between them and the ends; the
        // rings: three across.
        const float dp = dpRatioFor(window.width, window.height, window.scale, menuFit());
        CHECK(bubble->right - bubble->left == doctest::Approx(look.width * dp).epsilon(0.01));
        // In the middle of the window it hangs over the partner's head, as the original's.
        if (x == 50.0) {
          CHECK((bubble->left + bubble->right) / 2.0F ==
                doctest::Approx(static_cast<float>(window.width) / 2.0F).epsilon(0.002));
        }
      }
    }
  }
}

TEST_CASE(
    "the original's need bubble stays over the partner's head, even at a side of the window") {
  for (const bool stacked : {true, false}) {
    CAPTURE(stacked);
    Screen screen{"hud", "en"};
    screen.skin("original");
    screen.ui->setSetting("need_bubble_style", std::string{"classic"});
    screen.ui->setSetting("need_bubble_stack", stacked);
    screen.ui->show("hud");
    // One need is the original's bubble either way; off, several are too.
    publishPartner(*screen.ui, 1.0, stacked ? 1 : 5);
    screen.frames(40);
    const auto bubble = screen.ui->elementDrawnRect("hud", "field-partner-bubble");
    REQUIRE(bubble.has_value());
    // Within half a pixel: its corner sits on a whole one.
    CHECK(std::abs((bubble->left + bubble->right) / 2.0F - (1280.0F * 0.01F)) <= 0.5F);
  }
}

TEST_CASE("the shared need bubble styles keep five needs inside the window at every UI scale") {
  // An engine improvement (need_bubble_style): one look in every skin, every part of it (the
  // frame, the side pill, the bubbles around the most urgent) moved in from a side it would cross.
  for (const std::string_view style : {"tidy_pill", "balloon_chips", "thought_cloud"}) {
    for (const std::string_view skin : {"original", "modern"}) {
      for (const HudWindow& window : HudWindows) {
        for (const double x : {1.0, 50.0, 99.0}) {
          CAPTURE(style);
          CAPTURE(skin);
          CAPTURE(window.width);
          CAPTURE(window.scale);
          CAPTURE(x);
          Screen screen{"hud", "en"};
          showFiveNeeds(screen, {.skin = skin, .style = style, .window = window, .x = x});
          REQUIRE(screen.ui->elementHasClass("hud", "field-need-bubble", "count-5"));
          const Ui::Rect inside{.left = 0.0F,
                                .top = 0.0F,
                                .right = static_cast<float>(window.width),
                                .bottom = static_cast<float>(window.height)};
          for (int slot = 0; slot < 5; ++slot) {
            CAPTURE(slot);
            const auto drawn =
                screen.ui->elementDrawnRect("hud", std::format("field-need-bubble-slot-{}", slot));
            REQUIRE(drawn.has_value());
            CHECK(drawn->right - drawn->left > 0.0F);
            checkInside(*drawn, inside);
          }
          for (const std::string_view part :
               {"field-need-bubble-frame", "field-need-bubble-chips"}) {
            const auto drawn = screen.ui->elementDrawnRect("hud", part);
            if (drawn.has_value() && drawn->right > drawn->left) {
              checkInside(*drawn, inside);
            }
          }
        }
      }
    }
  }
}

TEST_CASE("the minimap's north mark sits on its own badge over the ring, in both looks") {
  for (const std::string_view skin : {"original", "modern"}) {
    CAPTURE(skin);
    Screen screen{"hud", "en"};
    screen.skin(skin);
    screen.ui->setSetting("minimap", std::string{"auto"});
    screen.ui->setSetting("minimap_size", std::string{"medium"});
    screen.ui->show("hud");
    screen.ui->setMinimap(fixture::walkableGrid(4, 2), "Bosque");
    screen.frames();
    const auto north = screen.ui->elementRect("hud", "minimap-north");
    const auto frame = screen.ui->elementRect("hud", "minimap-frame");
    REQUIRE(north.has_value());
    REQUIRE(frame.has_value());
    // On the top of the ring, crossing its edge: the badge is drawn over it, so the letter reads.
    CHECK(north->top < frame->top);
    CHECK(north->bottom > frame->top);
    for (const Ui::TextOverflow& overflow : screen.ui->overflowingTexts()) {
      MESSAGE(overflow.element << " '" << overflow.text << "' " << overflow.box << " by "
                               << overflow.overflow << " dp");
      CHECK_FALSE(overflow.element.contains("minimap"));
    }
  }
}

namespace {

// The need meters' state as the game publishes it (FieldHudView: hud.gauge.<i>), and the clock
// running, so the field status shows.
void publishGauges(Ui& ui, const std::array<double, 3>& fills, std::size_t activeNeed) {
  ui.setSetting("hud.shown", true);
  constexpr std::array<int, 3> Needs{0, 2, 3};
  for (std::size_t index = 0; index < Needs.size(); ++index) {
    ui.setSetting(std::format("hud.gauge.{}.need", index), static_cast<double>(Needs.at(index)));
    ui.setSetting(std::format("hud.gauge.{}.fill", index), fills.at(index));
    ui.setSetting(std::format("hud.need.{}.active", Needs.at(index)), index == activeNeed);
  }
  bump(ui, "hud.revision");
  ui.update();
}

constexpr std::size_t NoNeed = 3;

} // namespace

TEST_CASE("the need meters fill to the game's share, turn red when due and hide with the option") {
  Screen screen{"hud", "en"};
  screen.skin("pixel");
  screen.ui->show("hud");
  publishGauges(*screen.ui, {30.0, 140.0, 80.0}, 2);
  // The pixel look lays its bars out in the original's 25 pips (4 % each), rounding down.
  CHECK(screen.ui->styleProperty("hud", "field-gauge-0-fill", "width") == "28%");
  CHECK(screen.ui->styleProperty("hud", "field-gauge-1-fill", "width") == "100%");
  CHECK(screen.ui->styleProperty("hud", "field-gauge-2-fill", "width") == "80%");
  CHECK(screen.ui->elementHasClass("hud", "field-gauge-0", "hunger"));
  CHECK(screen.ui->elementHasClass("hud", "field-gauge-2", "tired"));
  CHECK(screen.ui->elementHasClass("hud", "field-gauge-2", "active"));
  CHECK_FALSE(screen.ui->elementHasClass("hud", "field-gauge-0", "active"));
  CHECK_FALSE(screen.ui->elementHasClass("hud", "field-gauges", "hidden"));
  screen.ui->setSetting("need_meters", false);
  screen.ui->update();
  CHECK(screen.ui->elementHasClass("hud", "field-gauges", "hidden"));
}

TEST_CASE("the pixel look's need meters stay in the window, clear of the bars, at every UI scale") {
  for (const HudWindow& window : HudWindows) {
    CAPTURE(window.width);
    CAPTURE(window.height);
    CAPTURE(window.scale);
    Screen screen{"hud", "en"};
    screen.skin("pixel");
    screen.ui->resize(window.width, window.height);
    screen.ui->setScale(window.scale);
    screen.ui->show("hud");
    publishGauges(*screen.ui, {50.0, 50.0, 50.0}, NoNeed);
    // Past the panel's slide in.
    screen.frames(20);
    const Ui::Rect whole{.left = 0.0F,
                         .top = 0.0F,
                         .right = static_cast<float>(window.width),
                         .bottom = static_cast<float>(window.height)};
    const auto bar = screen.ui->elementDrawnRect("hud", "field-meter-0");
    REQUIRE(bar.has_value());
    for (int index = 0; index < 3; ++index) {
      CAPTURE(index);
      const auto gauge = screen.ui->elementDrawnRect("hud", std::format("field-gauge-{}", index));
      REQUIRE(gauge.has_value());
      CHECK(gauge->right - gauge->left > 0.0F);
      checkInside(*gauge, whole);
      CHECK(gauge->right <= bar->left + 0.5F);
    }
  }
}

TEST_CASE("a danger mark hangs over the point the game names, and leaves when the game drops it") {
  Screen screen{"hud", "en"};
  screen.skin("pixel");
  screen.ui->show("hud");
  screen.ui->setSetting("hud.danger.3.visible", true);
  screen.ui->setSetting("hud.danger.3.x", 40.0);
  screen.ui->setSetting("hud.danger.3.y", 30.0);
  bump(*screen.ui, "hud.danger.revision");
  screen.frames(2);
  CHECK(screen.ui->elementHasClass("hud", "field-danger-3", "shown"));
  CHECK_FALSE(screen.ui->elementHasClass("hud", "field-danger-0", "shown"));
  const auto mark = screen.ui->elementDrawnRect("hud", "field-danger-3");
  REQUIRE(mark.has_value());
  CHECK(mark->right - mark->left > 0.0F);
  CHECK((mark->left + mark->right) / 2.0F == doctest::Approx(1280.0F * 0.4F).epsilon(0.01));
  CHECK(mark->bottom == doctest::Approx(720.0F * 0.3F).epsilon(0.01));
  screen.ui->setSetting("hud.danger.3.visible", false);
  bump(*screen.ui, "hud.danger.revision");
  screen.frames(2);
  CHECK_FALSE(screen.ui->elementHasClass("hud", "field-danger-3", "shown"));
}

TEST_CASE("the pick-up prompt stands over the pile it scoops, not mid-screen (#444)") {
  for (const std::string_view skin : {"modern", "original"}) {
    CAPTURE(skin);
    Screen screen{"care_hud", "en"};
    screen.skin(skin);
    screen.ui->setSetting("poop_care.on", true);
    screen.ui->setSetting("poop_care.prompt", std::string{"scoop"});
    screen.ui->setSetting("poop_care.prompt_x", 0.7);
    screen.ui->setSetting("poop_care.prompt_y", 0.8);
    screen.ui->show("care_hud", false);
    screen.frames(2);
    const auto prompt = screen.ui->elementDrawnRect("care_hud", "prompt");
    REQUIRE(prompt.has_value());
    CHECK((prompt->left + prompt->right) / 2.0F == doctest::Approx(1280.0F * 0.7F).epsilon(0.01));
    CHECK(prompt->bottom < 720.0F * 0.8F);
    CHECK(prompt->bottom > 720.0F * 0.8F - 60.0F);
    screen.ui->setSetting("poop_care.prompt_x", -1.0);
    screen.ui->setSetting("poop_care.prompt_y", -1.0);
    screen.frames(2);
    const auto centred = screen.ui->elementDrawnRect("care_hud", "prompt");
    REQUIRE(centred.has_value());
    CHECK((centred->left + centred->right) / 2.0F == doctest::Approx(640.0F).epsilon(0.01));
  }
}

} // namespace dwe::ui
