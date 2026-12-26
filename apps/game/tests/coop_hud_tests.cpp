#include <AssetId.hpp>
#include <FileSystem.hpp>
#include <LocalizationCatalog.hpp>
#include <Ui.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <array>
#include <chrono>
#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "GamePackUi.hpp"
#include "coop/hud/CoopHud.hpp"

namespace dwe::app {
namespace {

// The game pack from the source tree in memory, its English texts and the co-op HUD's document.
struct CoopHudUi : dwe::app::test::GamePackUi {
  CoopHudUi() : GamePackUi{"en", zonesPack, "packs/tests"} {
    load(CoopHudDocument, "ui/coop_hud/document");
  }

  // A zone whose name is centred with spaces, as the map banner's are.
  static void zonesPack(assets::MemoryFileSystem& memory) {
    memory.addFile("packs/tests/pack.yaml",
                   "id: tests\nversion: 0.1.0\nlayer: base\npriority: 2\n");
    memory.addFile("packs/tests/localization/en/test_zones.yaml",
                   "meadow: \"     North Meadow    \"\n");
  }

  [[nodiscard]] std::string text(std::string_view element) const {
    return ui->elementText(CoopHudDocument, element);
  }
  [[nodiscard]] bool shown(std::string_view element) const {
    return ui->isVisible(CoopHudDocument) && ui->elementShown(CoopHudDocument, element);
  }
};

const CoopPeerLabel Ana{.name = "Ana", .key = {}, .number = 0};

} // namespace

TEST_CASE("the co-op tag names the other player by its name, or by its role without one") {
  CHECK(coopPeerLabel(true, "Ana") == Ana);
  // A guest that sent no name is the room's second member: "Guest 1".
  CHECK(coopPeerLabel(true, "") ==
        CoopPeerLabel{.name = {}, .key = std::string{GuestPlayerText}, .number = 1});
  // An older host sends no name: the guest calls it "Host".
  CHECK(coopPeerLabel(false, "") ==
        CoopPeerLabel{.name = {}, .key = std::string{HostPlayerText}, .number = 0});
  // The host's name reaches the guest with its welcome.
  CHECK(coopPeerLabel(false, "Ana") == Ana);
}

TEST_CASE(
    "players sharing a name read apart by their place in the room, the duel menu too (#444)") {
  const std::vector<std::string> room{"Jugador", "Jugador", "Ana", "Jugador"};
  CHECK(distinctPeerLabel(CoopPeerLabel{.name = "Jugador", .key = {}}, 0, room).name ==
        "Jugador 1");
  CHECK(distinctPeerLabel(CoopPeerLabel{.name = "Jugador", .key = {}}, 3, room).name ==
        "Jugador 4");
  CHECK(distinctPeerLabel(Ana, 2, room) == Ana);
  const CoopPeerLabel unnamed{.name = {}, .key = std::string{GuestPlayerText}, .number = 1};
  CHECK(distinctPeerLabel(unnamed, 1, room) == unnamed);
}

TEST_CASE("the co-op tag shows only with a linked player whose head is in the running field") {
  const screens::WindowFraction middle{.x = 0.5, .y = 0.25};
  const CoopTagView shown = coopTagViewOf(Ana, middle, true);
  CHECK(shown.visible);
  CHECK(shown.x == doctest::Approx(50.0));
  CHECK(shown.y == doctest::Approx(25.0));
  CHECK(shown.peer == Ana);
  // No one linked, no projection, a stopped field or a head off the window: hidden, and empty, so
  // a hidden tag publishes nothing new while it stays hidden.
  CHECK(coopTagViewOf(std::nullopt, middle, true) == CoopTagView{});
  CHECK(coopTagViewOf(Ana, std::nullopt, true) == CoopTagView{});
  CHECK(coopTagViewOf(Ana, middle, false) == CoopTagView{});
  CHECK(coopTagViewOf(Ana, screens::WindowFraction{.x = -0.1, .y = 0.5}, true) == CoopTagView{});
  CHECK(coopTagViewOf(Ana, screens::WindowFraction{.x = 0.5, .y = 1.2}, true) == CoopTagView{});
}

TEST_CASE("losing the co-op link in play warns the host and sends the guest back to the title") {
  CHECK(coopLinkLoss(true, true) == CoopLinkLoss::PeerLeft);
  CHECK(coopLinkLoss(false, true) == CoopLinkLoss::HostLeft);
  // Out of play (the lobby, the title) the rooms screens say it themselves.
  CHECK(coopLinkLoss(true, false) == CoopLinkLoss::Quiet);
  CHECK(coopLinkLoss(false, false) == CoopLinkLoss::Quiet);
}

TEST_CASE("the co-op HUD draws the tag over the other player and hides with nothing to show") {
  CoopHudUi hud;
  CoopHud coop{*hud.ui};
  coop.showTag(coopTagViewOf(Ana, screens::WindowFraction{.x = 0.25, .y = 0.5}, true));
  coop.advance(0.016);
  hud.ui->update();
  REQUIRE(hud.ui->isVisible(CoopHudDocument));
  CHECK(hud.shown("tag"));
  CHECK(hud.text("tag-name") == "Ana");
  CHECK(hud.ui->styleProperty(CoopHudDocument, "tag", "left") == "25%");
  CHECK(hud.ui->styleProperty(CoopHudDocument, "tag", "top") == "50%");
  CHECK_FALSE(hud.shown("notice"));
  // The host seen from the guest: by its role, in the player's language.
  coop.showTag(
      coopTagViewOf(coopPeerLabel(false, ""), screens::WindowFraction{.x = 0.5, .y = 0.5}, true));
  hud.ui->update();
  CHECK(hud.text("tag-name") == "Host");
  // A guest with no name, by number.
  coop.showTag(
      coopTagViewOf(coopPeerLabel(true, ""), screens::WindowFraction{.x = 0.5, .y = 0.5}, true));
  hud.ui->update();
  CHECK(hud.text("tag-name") == "Guest 1");
  // Off the window the tag goes, and the document with it.
  coop.showTag(coopTagViewOf(Ana, std::nullopt, true));
  coop.advance(0.016);
  hud.ui->update();
  CHECK_FALSE(hud.ui->isVisible(CoopHudDocument));
}

TEST_CASE("a co-op notice names the player who left and goes after a few seconds") {
  CoopHudUi hud;
  CoopHud coop{*hud.ui};
  coop.notice(CoopDisconnectedText, Ana);
  hud.ui->update();
  REQUIRE(coop.noticeShown());
  CHECK(hud.shown("notice"));
  CHECK(hud.text("notice-text") == "Ana disconnected.");
  CHECK_FALSE(hud.shown("tag"));
  // A guest named by number, and a name with a pattern character, as they are.
  coop.notice(CoopDisconnectedText, coopPeerLabel(true, ""));
  hud.ui->update();
  CHECK(hud.text("notice-text") == "Guest 1 disconnected.");
  coop.notice(CoopDisconnectedText, coopPeerLabel(true, "100%"));
  hud.ui->update();
  CHECK(hud.text("notice-text") == "100% disconnected.");
  // The guest back at the title.
  coop.notice(CoopHostLeftText);
  hud.ui->update();
  CHECK(hud.text("notice-text") == "The host closed the room. You are back at the menu.");
  coop.advance(CoopHud::NoticeSeconds - 0.5);
  hud.ui->update();
  CHECK(hud.shown("notice"));
  coop.advance(1.0);
  hud.ui->update();
  CHECK_FALSE(coop.noticeShown());
  CHECK_FALSE(hud.ui->isVisible(CoopHudDocument));
}

TEST_CASE("a co-op notice lasts its four seconds of game time at any frame rate and battle speed") {
  constexpr double Tick = 1.0 / 60.0;
  // At 30 frames a second two ticks run each frame; a quick battle runs four, two of the clock's.
  for (const auto [ticksPerFrame, ticksPerTick] :
       {std::pair{1, 1}, std::pair{2, 1}, std::pair{4, 2}}) {
    CAPTURE(ticksPerFrame);
    CoopHudUi hud;
    CoopHud coop{*hud.ui};
    coop.notice(CoopBattleWaitsRebirthText);
    const int frames = static_cast<int>(std::lround(CoopHud::NoticeSeconds * 60.0)) /
                       (ticksPerFrame / ticksPerTick);
    for (int frame = 1; frame < frames; ++frame) {
      coop.advance(coopHudSeconds(ticksPerFrame, ticksPerTick, Tick));
    }
    CHECK(coop.noticeShown());
    coop.advance(coopHudSeconds(ticksPerFrame, ticksPerTick, Tick));
    coop.advance(coopHudSeconds(ticksPerFrame, ticksPerTick, Tick));
    CHECK_FALSE(coop.noticeShown());
  }
}

TEST_CASE("a guest's progress going home is told after the host's leaving, not hidden by it") {
  CoopHudUi hud;
  CoopHud coop{*hud.ui};
  coop.noticeNext(CoopWentHomeText, Ana);
  coop.notice(CoopHostLeftText);
  hud.ui->update();
  CHECK(hud.text("notice-text") == "The host closed the room. You are back at the menu.");
  coop.advance(CoopHud::NoticeSeconds + 0.1);
  hud.ui->update();
  REQUIRE(coop.noticeShown());
  CHECK(hud.text("notice-text") ==
        "Back from Ana's world: your partner and your bag are in your save.");
  coop.advance(CoopHud::NoticeSeconds + 0.1);
  coop.noticeNext(CoopCameHomeText, Ana, 8.0);
  coop.advance(0.016);
  hud.ui->update();
  CHECK(hud.text("notice-text") ==
        "Back from Ana's world: your partner and your bag came home with you.");
  coop.advance(6.0);
  CHECK(coop.noticeShown());
  coop.advance(2.5);
  CHECK_FALSE(coop.noticeShown());
}

TEST_CASE("a co-op notice that can wait comes up once the menu over the field closes") {
  CoopHudUi hud;
  CoopHud coop{*hud.ui};
  coop.hold(true);
  coop.noticeNext(CoopWentHomeText, Ana);
  coop.advance(CoopHud::NoticeSeconds * 3.0);
  CHECK_FALSE(coop.noticeShown());
  coop.hold(false);
  coop.advance(0.016);
  CHECK(coop.noticeShown());
  coop.advance(CoopHud::NoticeSeconds - 0.5);
  CHECK(coop.noticeShown());
  // A menu opened over it hides it, and it comes back for its whole time.
  coop.hold(true);
  coop.advance(0.016);
  hud.ui->update();
  CHECK_FALSE(hud.shown("notice"));
  coop.hold(false);
  coop.advance(0.016);
  coop.advance(CoopHud::NoticeSeconds - 0.5);
  hud.ui->update();
  CHECK(hud.shown("notice"));
  // One about the link stands over the menu.
  coop.notice(CoopHostLeftText);
  coop.hold(true);
  coop.advance(0.016);
  CHECK(coop.noticeShown());
}

TEST_CASE("the co-op HUD names a zone without the spaces of the map banner") {
  CoopHudUi hud;
  CoopHud coop{*hud.ui};
  coop.notice(CoopEnteredZoneText, Ana, CoopHud::NoticeSeconds, "test_zones.meadow");
  const std::array away{CoopAwayView{.peer = Ana, .zoneKey = "test_zones.meadow"}};
  coop.showAway(away);
  hud.ui->update();
  CHECK(hud.text("notice-text") == "Ana entered North Meadow.");
  CHECK(hud.text("away-1-zone") == "North Meadow");
}

TEST_CASE("the co-op notices held by a menu all come up after it, in order") {
  CoopHudUi hud;
  CoopHud coop{*hud.ui};
  coop.noticeNext(CoopCameHomeText, Ana);
  coop.advance(0.016);
  coop.hold(true);
  coop.advance(0.016);
  coop.noticeNext(CoopEnteredZoneText, Ana);
  coop.noticeNext(CoopHomeFailedText);
  // Where Ana went since takes the place of where she was.
  coop.noticeNext(CoopCameHereText, Ana);
  coop.advance(CoopHud::NoticeSeconds);
  CHECK_FALSE(coop.noticeShown());
  coop.hold(false);
  for (const std::string_view key : {CoopCameHomeText, CoopCameHereText, CoopHomeFailedText}) {
    coop.advance(0.016);
    REQUIRE(coop.noticeShown());
    CHECK(hud.ui->setting(CoopNoticeTextSetting) == ui::UiValue{std::string{key}});
    coop.advance(CoopHud::NoticeSeconds - 0.5);
    CHECK(coop.noticeShown());
    coop.advance(0.6);
  }
  CHECK_FALSE(coop.noticeShown());
}

TEST_CASE("a guest whose host goes quiet in a long load is told it waits, again while it lasts") {
  using std::chrono::milliseconds;
  CoopHostWait wait;
  CHECK_FALSE(wait.due(milliseconds{500}, milliseconds{1000}));
  CHECK(wait.due(CoopHostWait::QuietAfter, milliseconds{3000}));
  CHECK_FALSE(wait.due(milliseconds{3000}, milliseconds{4000}));
  CHECK(wait.due(milliseconds{6000}, milliseconds{6000}));
  // The host back: quiet again later starts over.
  CHECK_FALSE(wait.due(milliseconds{0}, milliseconds{6500}));
  CHECK(wait.due(milliseconds{2500}, milliseconds{7000}));
}

} // namespace dwe::app
