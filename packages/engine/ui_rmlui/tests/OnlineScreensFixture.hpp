#pragma once

// The online screens (packages/ui_classic/packs/ui_classic/ui/online_hub, online_profile,
// online_status, online_rooms, online_room and coop_hud; docs/modules/apps/game.md, «Online
// rooms»), fed the settings the game publishes: each stays whole inside the window at every UI
// scale under every skin, a long player name is squeezed into its column and a long room name is
// cut with "...".

#include <Ui.hpp>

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

#include "ScreenChecks.hpp"
#include "game_pack_fixture.hpp"

namespace dwe::ui::onlinetest {

using fixture::checkInside;
using fixture::Screen;

inline constexpr std::array<std::string_view, 5> Skins{"original", "ribbon", "modern", "pixel",
                                                       "devvago"};
inline constexpr std::string_view LongName = "WWWWWWWWWWWW";

struct Window {
  int width = 0;
  int height = 0;
  float scale = 1.0F;
};

inline constexpr std::array Windows{
    Window{.width = 1280, .height = 720, .scale = 1.0F},
    Window{.width = 1920, .height = 1080, .scale = 1.5F},
    Window{.width = 1024, .height = 768, .scale = 1.5F},
    Window{.width = 800, .height = 600, .scale = 2.0F},
};

inline void bumpRevision(Ui& ui) {
  const UiValue current = ui.setting("online.revision");
  const double* count = std::get_if<double>(&current);
  ui.setSetting("online.revision", (count == nullptr ? 0.0 : *count) + 1.0);
}

// The player's profile as the game publishes it, named `name`, with the six icons.
inline void publishProfile(Ui& ui, std::string_view name) {
  ui.setSetting("online.profile.name", std::string{name});
  ui.setSetting("online.profile.named", true);
  ui.setSetting("online.profile.icon", std::string{"crown"});
  ui.setSetting("online.profile.wins", 12.0);
  ui.setSetting("online.profile.losses", 3.0);
  ui.setSetting("online.profile.draft", std::string{});
  ui.setSetting("online.profile.relay_only", true);
  constexpr std::array<std::string_view, 6> Icons{"egg",    "device", "crown",
                                                  "swords", "tree",   "dumbbell"};
  ui.setSetting("online.icons", static_cast<double>(Icons.size()));
  for (std::size_t icon = 0; icon < Icons.size(); ++icon) {
    ui.setSetting(std::format("online.icon.{}.id", icon), std::string{Icons.at(icon)});
  }
}

// The list as the game publishes it: seven rooms, more than a page, the first one named `first`.
inline void publishList(Ui& ui, std::string_view first) {
  ui.setSetting("online.open", true);
  ui.setSetting("online.sample", false);
  ui.setSetting("online.sample_offered", false);
  ui.setSetting("online.list.state", std::string{"ready"});
  ui.setSetting("online.list.error", std::string{});
  constexpr int Rooms = 7;
  ui.setSetting("online.rooms", static_cast<double>(Rooms));
  for (int room = 0; room < Rooms; ++room) {
    const std::string prefix = std::format("online.room.{}.", room);
    ui.setSetting(prefix + "id", std::format("R{}AB", room + 2));
    ui.setSetting(prefix + "name",
                  room == 0 ? std::string{first} : std::format("Room number {}", room + 1));
    ui.setSetting(prefix + "name_key", std::string{});
    ui.setSetting(prefix + "mode", std::string{room % 3 == 2 ? "versus" : "campaign"});
    ui.setSetting(prefix + "players", room % 4 == 3 ? 2.0 : 1.0);
    ui.setSetting(prefix + "capacity", 2.0);
    ui.setSetting(prefix + "ping", 40.0 + 60.0 * room);
    ui.setSetting(prefix + "joinable", room % 4 != 3);
  }
  ui.setSetting("online.field", std::string{});
  ui.setSetting("online.filter", std::string{});
  ui.setSetting("online.code", std::string{});
  ui.setSetting("online.code_length", 4.0);
  ui.setSetting("online.quick", std::string{});
  ui.setSetting("online.notice", std::string{});
  constexpr std::array<std::string_view, 4> Modes{"campaign", "versus", "training", "free"};
  ui.setSetting("online.modes", static_cast<double>(Modes.size()));
  for (std::size_t mode = 0; mode < Modes.size(); ++mode) {
    ui.setSetting(std::format("online.mode.{}.id", mode), std::string{Modes.at(mode)});
    ui.setSetting(std::format("online.mode.{}.available", mode), mode == 0);
  }
  ui.setSetting("online.current.active", false);
  ui.setSetting("online.can_retry", false);
  publishProfile(ui, "Player");
  bumpRevision(ui);
}

// The room the player is in, as its host or as a guest, with two players, the other named `other`.
inline void publishRoom(Ui& ui, bool host, std::string_view other) {
  publishList(ui, "Room");
  ui.setSetting("online.current.active", true);
  ui.setSetting("online.current.code", std::string{"K7Q2"});
  ui.setSetting("online.current.name", std::string{host ? "" : other});
  ui.setSetting("online.current.name_key", std::string{});
  ui.setSetting("online.current.host", host);
  ui.setSetting("online.current.listed", true);
  ui.setSetting("online.current.phase", std::string{"connected"});
  ui.setSetting("online.current.mode", std::string{"campaign"});
  ui.setSetting("online.current.capacity", 2.0);
  ui.setSetting("online.current.error", std::string{});
  ui.setSetting("online.current.can_start", false);
  ui.setSetting("online.current.can_ready", !host);
  ui.setSetting("online.current.ready", false);
  ui.setSetting("online.current.members", 2.0);
  for (int member = 0; member < 2; ++member) {
    const std::string prefix = std::format("online.member.{}.", member);
    const bool local = (member == 0) == host;
    ui.setSetting(prefix + "name", local ? std::string{} : std::string{other});
    ui.setSetting(prefix + "name_key", std::string{});
    ui.setSetting(prefix + "host", member == 0);
    ui.setSetting(prefix + "ready", false);
    ui.setSetting(prefix + "local", local);
  }
  bumpRevision(ui);
}

// A room the player asked for that is still being set up (`phase` "connecting") or that failed
// ("closed", with a retry on offer).
inline void publishPending(Ui& ui, std::string_view phase) {
  publishRoom(ui, true, "Friend");
  ui.setSetting("online.current.phase", std::string{phase});
  const bool closed = phase == "closed";
  ui.setSetting("online.current.error", std::string{closed ? "server_unreachable" : ""});
  ui.setSetting("online.can_retry", closed);
  bumpRevision(ui);
}

inline Ui::Rect windowRect(const Window& window) {
  return fixture::windowOf(window.width, window.height);
}

inline bool squeezed(const Ui& ui, std::string_view document, std::string_view id) {
  return ui.styleProperty(document, id, "transform").contains("scale");
}

// The drawn text ends inside its column (squeezed when it needed to be).
inline void checkFits(const Ui& ui, std::string_view document, std::string_view id) {
  CAPTURE(id);
  const auto box = ui.elementDrawnRect(document, id);
  const auto text = ui.elementDrawnRect(document, std::format("{}-text", id));
  REQUIRE(box.has_value());
  REQUIRE(text.has_value());
  CHECK(text->right > text->left);
  CHECK(text->right <= box->right + 0.5F);
}

// The screen under a skin in a window of a size and a UI scale.
inline void fitToWindow(Screen& screen, std::string_view skin, const Window& window) {
  screen.skin(skin);
  screen.ui->resize(window.width, window.height);
  screen.ui->setScale(window.scale);
}

// Each element is shown and drawn inside the window.
inline void checkShownInside(const Ui& ui, std::string_view document,
                             std::initializer_list<std::string_view> ids, const Window& window) {
  for (const std::string_view id : ids) {
    CAPTURE(id);
    REQUIRE(ui.elementShown(document, id));
    const auto drawn = ui.elementDrawnRect(document, id);
    REQUIRE(drawn.has_value());
    checkInside(*drawn, windowRect(window));
  }
}

// A screen of the hub's, fed the room list and, unless `phase` is empty, a pending room.
inline void checkHubScreenInside(std::string_view skin, const Window& window,
                                 std::string_view document, std::string_view phase,
                                 std::initializer_list<std::string_view> ids) {
  CAPTURE(document);
  CAPTURE(phase);
  Screen screen{document, "es"};
  fitToWindow(screen, skin, window);
  publishList(*screen.ui, "Room");
  if (!phase.empty()) {
    publishPending(*screen.ui, phase);
  }
  screen.ui->show(document, true);
  screen.frames(30);
  REQUIRE(screen.ui->isVisible(document));
  checkShownInside(*screen.ui, document, ids, window);
}

} // namespace dwe::ui::onlinetest
