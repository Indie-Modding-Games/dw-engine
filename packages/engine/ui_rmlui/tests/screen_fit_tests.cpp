// The boxes placed as on the original's screen stay whole inside the window at every UI scale
// (packages/ui_classic/packs/ui_classic/ui/common/screen_fit.lua): a scale larger than the window
// allows drew the speech box past the window's bottom edge and cut its last rows.

#include <doctest/doctest.h>

#include <array>
#include <format>
#include <ostream>
#include <string>
#include <string_view>

#include "ScreenChecks.hpp"
#include "game_pack_fixture.hpp"

namespace dwe::ui {
namespace {

using fixture::checkInside;
using fixture::Screen;

struct ScreenWindow {
  int width = 0;
  int height = 0;
  float scale = 1.0F;

  friend std::ostream& operator<<(std::ostream& stream, const ScreenWindow& window) {
    return stream << window.width << "x" << window.height << " at " << window.scale;
  }
};

// 16:10 at the scale step the speech box first ran out at, 16:9 and 4:3 at larger steps, a small
// window at the largest.
constexpr std::array ScreenWindows{
    ScreenWindow{.width = 1680, .height = 1050, .scale = 1.15F},
    ScreenWindow{.width = 1280, .height = 720, .scale = 1.3F},
    ScreenWindow{.width = 1920, .height = 1080, .scale = 1.3F},
    ScreenWindow{.width = 1920, .height = 1080, .scale = 1.5F},
    ScreenWindow{.width = 1024, .height = 768, .scale = 1.5F},
    ScreenWindow{.width = 1280, .height = 720, .scale = 2.0F},
    ScreenWindow{.width = 800, .height = 600, .scale = 2.0F},
};

// The speech box with the speaker's row and three rows of text, the most it holds.
void publishSpeech(Ui& ui) {
  ui.setSetting("story_textbox.open", true);
  ui.setSetting("story_textbox.kind", std::string{"speech"});
  ui.setSetting("story_textbox.opening", 1.0);
  ui.setSetting("story_textbox.row_count", 4.0);
  ui.setSetting("story_textbox.row.0.runs", 1.0);
  ui.setSetting("story_textbox.row.0.run.0.text", std::string{"Speaker"});
  ui.setSetting("story_textbox.row.0.run.0.color", 7.0);
  for (int row = 1; row < 4; ++row) {
    ui.setSetting(std::format("story_textbox.row.{}.runs", row), 1.0);
    ui.setSetting(std::format("story_textbox.row.{}.run.0.text", row),
                  std::string{"A row of the page's text"});
    ui.setSetting(std::format("story_textbox.row.{}.run.0.color", row), 1.0);
  }
  ui.setSetting("story_textbox.revision", 1.0);
}

Ui::Rect windowRect(const ScreenWindow& window) {
  return fixture::windowOf(window.width, window.height);
}

void fitScreenToWindow(Screen& screen, std::string_view skin, const ScreenWindow& window) {
  screen.skin(skin);
  screen.ui->resize(window.width, window.height);
  screen.ui->setScale(window.scale);
}

} // namespace

TEST_CASE("the speech box and its rows stay inside the window at every UI scale") {
  for (const std::string_view skin : {"original", "modern"}) {
    for (const ScreenWindow& window : ScreenWindows) {
      CAPTURE(skin);
      CAPTURE(window);
      Screen screen{"story_textbox"};
      fitScreenToWindow(screen, skin, window);
      screen.ui->show("story_textbox");
      publishSpeech(*screen.ui);
      screen.frames();
      const auto box = screen.ui->elementDrawnRect("story_textbox", "box");
      REQUIRE(box.has_value());
      checkInside(*box, windowRect(window));
      for (int row = 0; row < 4; ++row) {
        CAPTURE(row);
        const auto drawn = screen.ui->elementDrawnRect("story_textbox", std::format("row-{}", row));
        REQUIRE(drawn.has_value());
        checkInside(*drawn, *box);
      }
    }
  }
}

TEST_CASE("a speech box that fits the window is drawn where it is laid out") {
  Screen screen{"story_textbox"};
  screen.skin("original");
  screen.ui->show("story_textbox");
  publishSpeech(*screen.ui);
  screen.frames();
  const auto laid = screen.ui->elementRect("story_textbox", "box");
  const auto drawn = screen.ui->elementDrawnRect("story_textbox", "box");
  REQUIRE(laid.has_value());
  REQUIRE(drawn.has_value());
  CHECK(drawn->left == doctest::Approx(laid->left));
  CHECK(drawn->top == doctest::Approx(laid->top));
  CHECK(drawn->right == doctest::Approx(laid->right));
  CHECK(drawn->bottom == doctest::Approx(laid->bottom));
  CHECK(screen.ui->styleProperty("story_textbox", "box", "transform").find("translate") ==
        std::string::npos);
}

TEST_CASE("the notices in the speech box's place stay inside the window at every UI scale") {
  for (const std::string_view document : {"field_item_notice", "award_notice"}) {
    for (const ScreenWindow& window : ScreenWindows) {
      CAPTURE(document);
      CAPTURE(window);
      Screen screen{document};
      fitScreenToWindow(screen, "original", window);
      screen.ui->show(document);
      screen.frames();
      const auto box = screen.ui->elementDrawnRect(document, "box");
      REQUIRE(box.has_value());
      checkInside(*box, windowRect(window));
    }
  }
}

TEST_CASE("the partner's status page stays inside the window at every UI scale") {
  for (const std::string_view skin : {"original", "modern"}) {
    for (const ScreenWindow& window : ScreenWindows) {
      CAPTURE(skin);
      CAPTURE(window);
      Screen screen{"partner_menu", "es"};
      fitScreenToWindow(screen, skin, window);
      screen.ui->setSetting("status_extras", true);
      screen.ui->show("partner_menu", true);
      screen.frames(30);
      for (const std::string_view id : {"panel", "tabs", "page-status", "prompts"}) {
        CAPTURE(id);
        // The original look's status page has no prompts row.
        if (!screen.ui->elementShown("partner_menu", id)) {
          continue;
        }
        const auto drawn = screen.ui->elementDrawnRect("partner_menu", id);
        REQUIRE(drawn.has_value());
        checkInside(*drawn, windowRect(window));
      }
      // The pointer finds the tabs where they are drawn: the original look draws its whole stage
      // smaller.
      if (skin != "original") {
        continue;
      }
      const auto tab = screen.ui->elementDrawnRect("partner_menu", "tab-tech");
      REQUIRE(tab.has_value());
      fixture::clickAt(
          screen, {.x = (tab->left + tab->right) / 2.0F, .y = (tab->top + tab->bottom) / 2.0F});
      CHECK(screen.ui->elementShown("partner_menu", "page-tech"));
    }
  }
}

TEST_CASE("the bag stays centred and whole after the window is made smaller") {
  // The players' report: opened in a big window and again in a smaller one, the bag came out
  // shrunk at the left.
  for (const std::string_view skin : {"original", "pixel", "devvago"}) {
    CAPTURE(skin);
    Screen screen{"partner_menu", "es"};
    fitScreenToWindow(screen, skin, {.width = 1920, .height = 1080, .scale = 1.0F});
    screen.ui->setSetting("partner_menu.start_page", std::string{"items"});
    screen.ui->show("partner_menu", true);
    screen.frames(30);
    screen.ui->hide("partner_menu");
    screen.ui->resize(1280, 720);
    screen.ui->show("partner_menu", true);
    screen.frames(30);
    const auto laid = screen.ui->elementRect("partner_menu", "panel");
    const auto drawn = screen.ui->elementDrawnRect("partner_menu", "panel");
    REQUIRE(laid.has_value());
    REQUIRE(drawn.has_value());
    CHECK((drawn->left + drawn->right) / 2.0F == doctest::Approx(640.0F).epsilon(0.01));
    CHECK(drawn->right - drawn->left == doctest::Approx(laid->right - laid->left).epsilon(0.01));
  }
}

TEST_CASE("the carer's level on the partner's status page covers nothing of the panel (#444)") {
  for (const std::string_view skin : {"original", "ribbon", "modern", "pixel", "devvago"}) {
    for (const ScreenWindow window : {ScreenWindow{.width = 1280, .height = 720, .scale = 1.0F},
                                      ScreenWindow{.width = 1024, .height = 768, .scale = 1.0F}}) {
      CAPTURE(skin);
      CAPTURE(window.width);
      Screen screen{"partner_menu", "es"};
      fitScreenToWindow(screen, skin, window);
      screen.ui->setSetting("status_extras", true);
      screen.ui->setSetting("poop_care.on", true);
      screen.ui->setSetting("poop_care.kit", true);
      screen.ui->setSetting("poop_care.level", std::string{"poop_care.level.novice"});
      screen.ui->show("partner_menu", true);
      screen.frames(30);
      REQUIRE(screen.ui->elementShown("partner_menu", "status-carer"));
      const auto carer = screen.ui->elementDrawnRect("partner_menu", "status-carer");
      const auto panel = screen.ui->elementDrawnRect("partner_menu", "panel");
      REQUIRE(carer.has_value());
      REQUIRE(panel.has_value());
      CHECK(carer->top >= panel->bottom);
      if (screen.ui->elementShown("partner_menu", "prompts")) {
        const auto prompts = screen.ui->elementDrawnRect("partner_menu", "prompts");
        REQUIRE(prompts.has_value());
        CHECK((carer->right <= prompts->left || carer->top >= prompts->bottom ||
               carer->bottom <= prompts->top));
      }
      checkInside(*carer, windowRect(window));
    }
  }
}

TEST_CASE("the shop's window opens clear of the money box in every skin") {
  // The tester's report: in the original look «Anything else?» covered the money box's right side.
  for (const std::string_view skin : {"original", "ribbon", "modern", "pixel", "devvago"}) {
    CAPTURE(skin);
    Screen screen{"shop_menu", "es"};
    screen.skin(skin);
    screen.ui->setSetting("shop.money", 1400.0);
    screen.ui->setSetting("shop.bits_shown", true);
    screen.ui->setSetting("shop.phase", std::string{"talk"});
    screen.ui->setSetting("shop.revision", 1.0);
    screen.ui->show("shop_menu");
    screen.frames();
    REQUIRE_FALSE(screen.ui->elementHasClass("shop_menu", "bits-box", "hidden"));
    const auto bits = screen.ui->elementDrawnRect("shop_menu", "bits-box");
    const auto panel = screen.ui->elementDrawnRect("shop_menu", "panel");
    REQUIRE(bits.has_value());
    REQUIRE(panel.has_value());
    const bool apart = panel->left >= bits->right || panel->top >= bits->bottom ||
                       panel->right <= bits->left || panel->bottom <= bits->top;
    CHECK(apart);
  }
}

} // namespace dwe::ui
