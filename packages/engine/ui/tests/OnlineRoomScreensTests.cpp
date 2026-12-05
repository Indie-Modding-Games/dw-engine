#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "OnlineScreensFixture.hpp"

namespace dwe::ui::onlinetest {

TEST_CASE("the online search stays inside the window at every UI scale under every skin") {
  for (const std::string_view skin : Skins) {
    for (const Window& window : Windows) {
      CAPTURE(skin);
      CAPTURE(window.width);
      CAPTURE(window.scale);
      Screen screen{"online_rooms", "es"};
      fitToWindow(screen, skin, window);
      publishList(*screen.ui, "Room");
      screen.ui->show("online_rooms", true);
      screen.frames(30);
      checkShownInside(
          *screen.ui, "online_rooms",
          {"stage", "list-box", "search-box", "code-box", "actions-box", "row-5", "prompts"},
          window);
    }
  }
}

TEST_CASE("the search's key prompts sit in the middle of their framed bar") {
  for (const std::string_view skin : {"original", "pixel", "devvago"}) {
    for (const std::string_view language : {"es", "ko"}) {
      CAPTURE(skin);
      CAPTURE(language);
      Screen screen{"online_rooms", language};
      screen.skin(skin);
      publishList(*screen.ui, "Room");
      screen.ui->show("online_rooms", true);
      screen.frames(30);
      const auto bar = screen.ui->elementRect("online_rooms", "prompts");
      const auto key = screen.ui->elementRect("online_rooms", "prompt-confirm");
      REQUIRE(bar.has_value());
      REQUIRE(key.has_value());
      INFO(std::format("bar {}..{}, key {}..{}", bar->top, bar->bottom, key->top, key->bottom));
      CHECK(std::abs(((key->top + key->bottom) / 2.0F) - ((bar->top + bar->bottom) / 2.0F)) <=
            4.0F);
    }
  }
}

TEST_CASE("the online room stays inside the window at every UI scale, as host and as guest") {
  for (const std::string_view skin : Skins) {
    for (const bool host : {true, false}) {
      for (const Window& window : Windows) {
        CAPTURE(skin);
        CAPTURE(host);
        CAPTURE(window.width);
        CAPTURE(window.scale);
        Screen screen{"online_room", "es"};
        fitToWindow(screen, skin, window);
        publishRoom(*screen.ui, host, "Friend");
        screen.ui->show("online_room", true);
        screen.frames(30);
        REQUIRE(screen.ui->isVisible("online_room"));
        CHECK(screen.ui->elementShown("online_room", host ? "modes-box" : "mode-card"));
        CHECK_FALSE(screen.ui->elementShown("online_room", host ? "mode-card" : "modes-box"));
        for (const std::string_view id :
             {"stage", "info-box", "players-box", "start", "leave", "code-chip", "toast"}) {
          CAPTURE(id);
          const auto drawn = screen.ui->elementDrawnRect("online_room", id);
          REQUIRE(drawn.has_value());
          checkInside(*drawn, windowRect(window));
        }
        // The host has no ready mark; the code to share shows for both.
        CHECK(screen.ui->elementHasClass("online_room", "member-1", "host"));
        CHECK_FALSE(screen.ui->elementHasClass("online_room", "member-1", "ready"));
        CHECK(screen.ui->elementText("online_room", "chip-code") == "K7Q2");
      }
    }
  }
}

TEST_CASE("the room's notice and labels stay inside their boxes in every skin and language") {
  constexpr std::array<std::string_view, 9> Languages{"en", "es", "pt", "fr", "de",
                                                      "ru", "zh", "ko", "ja"};
  for (const std::string_view language : Languages) {
    for (const bool progress : {false, true}) {
      Screen screen{"online_room", language};
      publishRoom(*screen.ui, false, "Friend");
      screen.ui->setSetting("online.current.in_progress", progress);
      bumpRevision(*screen.ui);
      screen.ui->show("online_room", true);
      for (const std::string_view skin : Skins) {
        CAPTURE(language);
        CAPTURE(progress);
        CAPTURE(skin);
        screen.skin(skin);
        screen.frames(30);
        REQUIRE_FALSE(screen.ui->elementText("online_room", "toast-text").empty());
        const auto notice = screen.ui->elementRect("online_room", "toast-text");
        const auto box = screen.ui->elementRect("online_room", "toast");
        REQUIRE(notice.has_value());
        REQUIRE(box.has_value());
        checkInside(*notice, *box);
        for (const std::string_view value : {"info-room", "info-host", "info-mode", "info-state",
                                             "info-players", "info-visibility"}) {
          CAPTURE(value);
          const auto column = screen.ui->elementDrawnRect("online_room", value);
          const auto text =
              screen.ui->elementDrawnRect("online_room", std::string{value} + "-text");
          REQUIRE(column.has_value());
          REQUIRE(text.has_value());
          CHECK(text->right <= column->right + 0.5F);
        }
        for (const Ui::TextOverflow& overflow : screen.ui->overflowingTexts()) {
          CAPTURE(overflow.element);
          CAPTURE(overflow.text);
          CHECK(overflow.document != "online_room");
        }
      }
    }
  }
}

TEST_CASE("a long room or player name is squeezed into its column, a short one is not") {
  for (const std::string_view skin : Skins) {
    CAPTURE(skin);
    {
      Screen screen{"online_rooms", "es"};
      screen.skin(skin);
      publishList(*screen.ui, std::format("{} {}", LongName, LongName));
      screen.ui->show("online_rooms", true);
      screen.frames(30);
      checkFits(*screen.ui, "online_rooms", "row-1-name");
      CHECK_FALSE(squeezed(*screen.ui, "online_rooms", "row-2-name-text"));
    }
    {
      Screen screen{"online_room", "es"};
      screen.skin(skin);
      publishRoom(*screen.ui, false, LongName);
      screen.ui->show("online_room", true);
      screen.frames(30);
      // The host is the other player: a long name in the players column and on the card.
      checkFits(*screen.ui, "online_room", "member-1-name");
      checkFits(*screen.ui, "online_room", "info-host");
      CHECK_FALSE(squeezed(*screen.ui, "online_room", "member-2-name-text"));
    }
  }
}

TEST_CASE("an empty or unavailable room list says so instead of showing rows") {
  Screen screen{"online_rooms", "es"};
  publishList(*screen.ui, "Room");
  screen.ui->setSetting("online.rooms", 0.0);
  bumpRevision(*screen.ui);
  screen.ui->show("online_rooms", true);
  screen.frames(10);
  CHECK(screen.ui->elementShown("online_rooms", "list-message"));
  CHECK_FALSE(screen.ui->elementShown("online_rooms", "row-1"));
  // Without the network's list: why, and the way in by code.
  screen.ui->setSetting("online.list.state", std::string{"unavailable"});
  screen.ui->setSetting("online.list.error", std::string{"directory_unavailable"});
  bumpRevision(*screen.ui);
  screen.frames(5);
  CHECK(screen.ui->elementShown("online_rooms", "list-message"));
  CHECK_FALSE(screen.ui->elementText("online_rooms", "list-message-text").empty());
}

} // namespace dwe::ui::onlinetest
