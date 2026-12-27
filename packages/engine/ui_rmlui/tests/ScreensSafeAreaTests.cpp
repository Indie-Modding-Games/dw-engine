// Every screen of the pack on a wide phone, with its cut-out on the left or on the right: no text,
// picture or button under it, in any skin (docs/architecture/ui.md, «The safe area»).

#include <PlatformEvents.hpp>
#include <Ui.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <vector>

#include "ScreenChecks.hpp"
#include "game_pack_fixture.hpp"

namespace dwe::ui {
namespace {

using fixture::Screen;

constexpr int PhoneWidth = 1600;
constexpr int PhoneHeight = 720;

// How far the cut-out reaches in: it is on one side or on the other as the phone is turned.
struct CutOut {
  float left = 0.0F;
  float right = 0.0F;
};

constexpr std::array CutOuts{CutOut{.left = 90.0F}, CutOut{.right = 90.0F}};
constexpr float Tolerance = 0.5F;
constexpr platform::GamepadId TouchPad = 1;
constexpr std::array Skins{std::string_view{"original"}, std::string_view{"ribbon"},
                           std::string_view{"modern"}, std::string_view{"pixel"},
                           std::string_view{"devvago"}};
constexpr std::string_view Folder = "ui/";
constexpr std::string_view Document = "/document";
// The screens the game shows without taking the input.
constexpr std::array Plain{std::string_view{"bug_report"},
                           std::string_view{"care_hud"},
                           std::string_view{"controls"},
                           std::string_view{"coop_duel"},
                           std::string_view{"coop_hud"},
                           std::string_view{"curling_hud"},
                           std::string_view{"dev_assets"},
                           std::string_view{"digibuddy"},
                           std::string_view{"evolution_notice"},
                           std::string_view{"field_numbers"},
                           std::string_view{"fishing_hud"},
                           std::string_view{"gym_slots"},
                           std::string_view{"gym_stats"},
                           std::string_view{"hud"},
                           std::string_view{"lives_box"},
                           std::string_view{"money_box"},
                           std::string_view{"naming_box"},
                           std::string_view{"pause_box"},
                           std::string_view{"save_indicator"},
                           std::string_view{"software_notice"},
                           std::string_view{"screenshot_notice"},
                           std::string_view{"story_textbox"},
                           std::string_view{"stream_notice"},
                           std::string_view{"tamer_look"},
                           std::string_view{"touch_layout_editor"},
                           std::string_view{"tournament_bracket"},
                           std::string_view{"tournament_match"},
                           std::string_view{"ui_notice"}};

std::vector<std::string> screensOf(const assets::VirtualFileSystem& files) {
  std::vector<std::string> names;
  for (const assets::AssetId& id : files.ids()) {
    const std::string_view text = id.str();
    if (text.starts_with(Folder) && text.ends_with(Document)) {
      const auto name = text.substr(Folder.size(), text.size() - Folder.size() - Document.size());
      if (!name.contains('/')) {
        names.emplace_back(name);
      }
    }
  }
  return names;
}

// A band from one side of the window to the other is a backdrop, which may go under the cut-out.
bool isBackdrop(const UiInspection::Rect& rect) {
  return (rect.left <= 0.0F && rect.right >= static_cast<float>(PhoneWidth)) ||
         (rect.top <= 0.0F && rect.bottom >= static_cast<float>(PhoneHeight));
}

bool isClear(const UiInspection::Rect& rect, const CutOut& cut) {
  const float right = static_cast<float>(PhoneWidth) - cut.right;
  return isBackdrop(rect) || ((cut.left == 0.0F || rect.left >= cut.left - Tolerance) &&
                              (cut.right == 0.0F || rect.right <= right + Tolerance));
}

void checkScreen(Screen& screen, const CutOut& cut, const std::string& name) {
  CAPTURE(name);
  const auto id = assets::AssetId::parse(std::string{Folder} + name + std::string{Document});
  REQUIRE(id.has_value());
  REQUIRE(screen.ui->loadDocument(name, *id));
  screen.ui->show(name, !std::ranges::contains(Plain, std::string_view{name}));
  screen.frames(15);
  for (const UiInspection::Rect& rect : screen.ui->drawnRectsIn(name)) {
    CAPTURE(rect.left);
    CAPTURE(rect.right);
    CHECK(isClear(rect, cut));
  }
  screen.ui->hide(name);
  screen.frames(1);
}

void checkSkin(const CutOut& cut, std::string_view skin) {
  CAPTURE(skin);
  Screen screen{"hud", "en"};
  const std::vector<std::string> names = screensOf(*screen.content.files);
  REQUIRE(names.size() > Plain.size());
  screen.ui->handleEvent(platform::WindowResized{.width = PhoneWidth, .height = PhoneHeight});
  // The on-screen controls: the screens have a layout for them.
  screen.input.handle(platform::GamepadConnected{
      .id = TouchPad, .family = platform::GamepadFamily::Touch, .name = "touch"});
  screen.skin(skin);
  screen.ui->setSetting("safe_area.left", static_cast<double>(cut.left));
  screen.ui->setSetting("safe_area.right", static_cast<double>(cut.right));
  // The map's pin follows its picture, so it goes to the middle of it.
  screen.ui->setSetting("world_map.me_x", static_cast<double>(PhoneWidth) / 2.0);
  screen.ui->setSetting("world_map.me_y", static_cast<double>(PhoneHeight) / 2.0);
  for (const std::string& name : names) {
    checkScreen(screen, cut, name);
  }
}

} // namespace

TEST_CASE("no screen draws under a wide phone's cut-out, turned either way, in any skin") {
  for (const CutOut& cut : CutOuts) {
    CAPTURE(cut.left);
    for (const std::string_view skin : Skins) {
      checkSkin(cut, skin);
    }
  }
}

} // namespace dwe::ui
