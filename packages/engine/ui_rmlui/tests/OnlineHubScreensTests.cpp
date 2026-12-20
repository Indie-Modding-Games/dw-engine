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

TEST_CASE(
    "the multiplayer hub, the profile and the status screen stay inside the window under every skin") {
  for (const std::string_view skin : Skins) {
    for (const Window& window : Windows) {
      CAPTURE(skin);
      CAPTURE(window.width);
      CAPTURE(window.scale);
      checkHubScreenInside(skin, window, "online_hub", "",
                           {"panel", "player-card", "entry-rooms", "entry-back", "prompts"});
      checkHubScreenInside(skin, window, "online_profile", "",
                           {"panel", "name-field", "icon-6", "relay-field", "relay-hint",
                            "record-row", "profile-back", "prompts"});
      checkHubScreenInside(skin, window, "online_status", "connecting",
                           {"panel", "status-icon", "back", "prompts"});
      checkHubScreenInside(skin, window, "online_status", "closed",
                           {"panel", "status-text", "retry", "back", "prompts"});
    }
  }
}

TEST_CASE(
    "the profile's connection row sits between the icons and the record, on under every skin") {
  for (const std::string_view skin : Skins) {
    for (const std::string_view language : {"en", "es"}) {
      CAPTURE(skin);
      CAPTURE(language);
      Screen screen{"online_profile", language};
      screen.skin(skin);
      publishList(*screen.ui, "Room");
      screen.ui->show("online_profile", true);
      screen.frames(30);
      const auto rect = [&](std::string_view id) {
        CAPTURE(id);
        const auto drawn = screen.ui->elementDrawnRect("online_profile", id);
        REQUIRE(drawn.has_value());
        return *drawn;
      };
      constexpr float Tolerance = 0.5F;
      // Nothing overlaps: the icon's name, the connection, its hint, the record, the note, Back.
      CHECK(rect("relay-field").top >= rect("icon-name").bottom - Tolerance);
      CHECK(rect("relay-hint").top >= rect("relay-field").bottom - Tolerance);
      CHECK(rect("record-row").top >= rect("relay-hint").bottom - Tolerance);
      CHECK(rect("profile-back").top >= rect("saved-note").bottom - Tolerance);
      // The value says relay only, and fits its row.
      CHECK(screen.ui->elementHasClass("online_profile", "relay-value", "on"));
      CHECK_FALSE(screen.ui->elementText("online_profile", "relay-value").empty());
      CHECK(rect("relay-value").right <= rect("panel").right + Tolerance);
    }
  }
}

TEST_CASE("the profile's name keeps the keyboard and what is typed when the pointer goes to Back") {
  Screen screen{"online_profile"};
  publishProfile(*screen.ui, "Player");
  screen.ui->show("online_profile", true);
  screen.frames(30);
  REQUIRE(screen.ui->focusedElementId("online_profile") == "name-field");
  CHECK(screen.ui->elementText("online_profile", "prompt-confirm").contains(">Space<"));

  screen.press(input::keys::Space);
  const auto sent = [&screen](std::string_view name) {
    const std::vector<UiCommand> commands = screen.ui->takeCommands();
    return std::ranges::any_of(commands,
                               [name](const UiCommand& command) { return command.name == name; });
  };
  CHECK(sent("online_field"));
  screen.ui->setSetting("online.field", std::string{"name"});
  screen.ui->setSetting("online.profile.draft", std::string{"Antho"});
  bumpRevision(*screen.ui);
  screen.frames(4);
  // While the name takes letters the prompts name the keys that keep and erase them.
  CHECK(screen.ui->elementText("online_profile", "prompt-confirm").contains(">Enter<"));
  CHECK(screen.ui->elementText("online_profile", "prompt-cancel").contains(">Backspace<"));

  const auto back = screen.ui->elementCenter("online_profile", "profile-back");
  REQUIRE(back.has_value());
  screen.ui->handleEvent(platform::MouseMoved{.x = back->x, .y = back->y});
  screen.frames(2);
  CHECK(screen.ui->focusedElementId("online_profile") == "name-field");

  fixture::leftClick(screen);
  CHECK(sent("online_profile_save"));
  CHECK_FALSE(screen.ui->isVisible("online_profile"));
}

TEST_CASE("the connecting screen offers only to cancel, a failed room offers to retry") {
  for (const std::string_view skin : Skins) {
    CAPTURE(skin);
    Screen screen{"online_status", "es"};
    screen.skin(skin);
    publishPending(*screen.ui, "connecting");
    screen.ui->show("online_status", true);
    screen.frames(10);
    CHECK(screen.ui->elementShown("online_status", "back"));
    CHECK_FALSE(screen.ui->elementShown("online_status", "retry"));
    // Only what changes when it fails: a whole new room would show the lobby for a moment.
    screen.ui->setSetting("online.current.phase", std::string{"closed"});
    screen.ui->setSetting("online.current.error", std::string{"server_unreachable"});
    screen.ui->setSetting("online.can_retry", true);
    bumpRevision(*screen.ui);
    screen.frames(10);
    REQUIRE(screen.ui->isVisible("online_status"));
    CHECK(screen.ui->elementShown("online_status", "retry"));
    CHECK_FALSE(screen.ui->elementText("online_status", "status-text").empty());
  }
}

TEST_CASE("the co-op notice stays inside the window under every skin") {
  constexpr std::array<std::string_view, 5> Notices{
      "online.coop.disconnected", "online.coop.guest_not_saved", "online.coop.guest_other_variant",
      "online.coop.guest_other_variant_kept", "online.coop.player_other_variant"};
  for (const std::string_view skin : Skins) {
    for (const Window& window : Windows) {
      for (const std::string_view notice : Notices) {
        CAPTURE(skin);
        CAPTURE(window.width);
        CAPTURE(window.scale);
        CAPTURE(notice);
        Screen screen{"coop_hud", "es"};
        fitToWindow(screen, skin, window);
        screen.ui->setSetting("coop_hud.tag.visible", true);
        screen.ui->setSetting("coop_hud.tag.x", 50.0);
        screen.ui->setSetting("coop_hud.tag.y", 50.0);
        screen.ui->setSetting("coop_hud.tag.name", std::string{LongName});
        screen.ui->setSetting("coop_hud.notice.shown", true);
        screen.ui->setSetting("coop_hud.notice.text", std::string{notice});
        screen.ui->setSetting("coop_hud.notice.name", std::string{LongName});
        screen.ui->show("coop_hud", true);
        screen.frames(10);
        checkShownInside(*screen.ui, "coop_hud", {"tag", "notice"}, window);
        CHECK(screen.ui->elementText("coop_hud", "notice-text").contains(LongName));
      }
    }
  }
}

TEST_CASE("a long player name is squeezed on the hub and the profile, a long room name is cut") {
  const std::string longRoom = std::format("{} {} {}", LongName, LongName, LongName);
  for (const std::string_view skin : Skins) {
    CAPTURE(skin);
    for (const auto& [document, id] :
         {std::pair{"online_hub", "player-name"}, std::pair{"online_profile", "head-name"}}) {
      CAPTURE(document);
      Screen screen{document, "es"};
      screen.skin(skin);
      publishList(*screen.ui, "Room");
      publishProfile(*screen.ui, LongName);
      bumpRevision(*screen.ui);
      screen.ui->show(document, true);
      screen.frames(30);
      checkFits(*screen.ui, document, id);
    }
    {
      Screen screen{"online_room", "es"};
      screen.skin(skin);
      publishRoom(*screen.ui, false, longRoom);
      screen.ui->show("online_room", true);
      screen.frames(30);
      const std::string shown = screen.ui->elementText("online_room", "info-room-text");
      CAPTURE(shown);
      CHECK(shown.ends_with("..."));
      CHECK(shown.size() < longRoom.size());
      checkFits(*screen.ui, "online_room", "info-room");
    }
    {
      Screen screen{"online_rooms", "es"};
      screen.skin(skin);
      publishList(*screen.ui, longRoom);
      screen.ui->show("online_rooms", true);
      screen.frames(30);
      CHECK(screen.ui->elementText("online_rooms", "row-1-name-text").ends_with("..."));
      CHECK_FALSE(screen.ui->elementText("online_rooms", "row-2-name-text").ends_with("..."));
    }
  }
}

} // namespace dwe::ui::onlinetest
