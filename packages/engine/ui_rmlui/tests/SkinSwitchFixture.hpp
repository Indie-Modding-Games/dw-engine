#pragma once

// What the tests of the skins share: the game pack with the test skin's mod in memory, a UI over
// them with the game's texts, and the screens the game loads.

#include <InputState.hpp>
#include <LocalizationCatalog.hpp>
#include <LogRing.hpp>
#include <PlatformEvents.hpp>
#include <RmlUiBackend.hpp>
#include <SkinCatalog.hpp>
#include <Ui.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <format>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "UiTestFixture.hpp"
#include "game_pack_fixture.hpp"

namespace dwe::ui::skintest {

using uitest::catalogIn;
using uitest::FakeClock;
using uitest::frame;
using uitest::idOf;
using uitest::press;
using uitest::Tick;

// The screens the game loads, each by the name its skin styles it under.
inline constexpr std::array<std::string_view, 6> Screens{"hud",    "pause_menu",   "main_menu",
                                                         "battle", "partner_menu", "save_slots"};

// The other screens that take the pause menu's panel and entries in both looks (skin.yaml).
inline constexpr std::array<std::string_view, 19> PanelScreens{
    "destination_choice", "dialog",      "new_game_rules", "sleep_menu",
    "gym_stats",          "shop_menu",   "naming_box",     "fishing_bait",
    "fishing_notice",     "gym_slots",   "egg_box",        "new_game_mode",
    "dev_menu",           "versus",      "skin_picker",    "new_game_randomizer",
    "story_textbox",      "collections", "tamer_look"};

// The screens with a look of their own in every skin, loaded with the rest to check they load
// cleanly.
inline constexpr std::array<std::string_view, 12> OwnLookScreens{
    "online_hub", "online_profile", "online_status", "online_rooms", "online_room", "coop_hud",
    "card_duel",  "card_duel_hub",  "card_market",   "card_deck",    "world_map",   "controls"};

// The screens whose modern sheets the other skins keep off with skin-original (skin.yaml
// document_classes).
inline constexpr std::array<std::string_view, 20> ScopedScreens{
    "award_notice",      "field_item_notice",  "lives_box",        "curling_hud",
    "bug_report",        "fishing_hud",        "money_box",        "pause_box",
    "save_indicator",    "tournament_bracket", "tournament_match", "tournament_schedule",
    "care_achievements", "discard_menu",       "card_shop",        "item_keeper",
    "merit_shop",        "bird_transport",     "jukebox",          "trade_menu"};

// The game pack and the test skin's mod pack from the source tree, a stand-in for the base pack, a
// pack for the tests' own files and an empty mod pack, all in memory. Base, game and tests are the
// engine's own packs (PackOrigin::Engine), whose documents run their Lua; test_contrast and mod are
// mods, whose documents do not.
struct Content : uitest::PackFiles {
  Content() : PackFiles{fixture::teamPack()} {
    fixture::copyFolder(memory, DWE_SKIN_TEST_PACK, "packs/test_contrast");
    memory.addFile("packs/base/pack.yaml", "id: base\nversion: 0.1.0\nlayer: base\npriority: 0\n");
    // Above the game pack, so the tests' files override its own.
    memory.addFile("packs/tests/pack.yaml",
                   "id: tests\nversion: 0.1.0\nlayer: base\npriority: 2\n");
    memory.addFile("packs/mod/pack.yaml",
                   "id: mod\nversion: 0.1.0\nlayer: mods\npriority: 1\napi: \"1.x\"\n");
  }

  assets::VirtualFileSystem& mount() {
    const auto location = [this](std::string_view root, assets::PackOrigin origin) {
      return assets::PackLocation{
          .fileSystem = &memory, .root = std::string{root}, .origin = origin};
    };
    const std::vector<assets::PackLocation> locations{
        location("packs/base", assets::PackOrigin::Engine),
        location("packs/game", assets::PackOrigin::Engine),
        location(fixture::ClassicUiRoot, assets::PackOrigin::Engine),
        location("packs/test_contrast", assets::PackOrigin::Mod),
        location("packs/tests", assets::PackOrigin::Engine),
        location("packs/mod", assets::PackOrigin::Mod)};
    return mountAt(locations);
  }
};

inline std::unique_ptr<Ui> createUi(const assets::VirtualFileSystem& files,
                                    const localization::Catalog& texts,
                                    FakeClock* hotReloadClock = nullptr) {
  UiDesc desc = uitest::testUiDesc(files);
  desc.texts = &texts;
  if (hotReloadClock != nullptr) {
    desc.hotReload = true;
    uitest::followClock(desc, *hotReloadClock);
  }
  return uitest::createUi(desc);
}

// A UI whose animations follow `clock`, without hot reload.
inline std::unique_ptr<Ui> createClockedUi(const assets::VirtualFileSystem& files,
                                           const localization::Catalog& texts,
                                           const FakeClock& clock) {
  UiDesc desc = uitest::testUiDesc(files);
  desc.texts = &texts;
  uitest::followClock(desc, clock);
  return uitest::createUi(desc);
}

// Runs the UI frame by frame, as the game does, up to `seconds`.
inline void advanceTo(Ui& ui, FakeClock& clock, double seconds) {
  while (clock.now < seconds) {
    clock.now = std::min(seconds, clock.now + Tick);
    ui.update();
  }
}

// Runs `ticks` frames of the UI with no input, for its transitions to settle.
inline void settle(Ui& ui, input::InputState& input, int ticks) {
  for (int tick = 0; tick < ticks; ++tick) {
    frame(ui, input);
  }
}

inline void addOriginalArt(Content& content) {
  for (const fixture::ArtStandIn& art : fixture::OriginalArt) {
    content.memory.addFile(std::filesystem::path{"packs/base"} / art.path,
                           fixture::whitePng(art.width, art.height));
  }
  content.memory.addFile("packs/base/map/trai00/texture4/001.png", fixture::whitePng(256, 256));
}

// The packs with the stand-ins for the disc's art, mounted.
inline assets::VirtualFileSystem& mountWithOriginalArt(Content& content) {
  addOriginalArt(content);
  return content.mount();
}

inline void loadDocumentsOf(Ui& ui, std::span<const std::string_view> screens) {
  for (const std::string_view screen : screens) {
    REQUIRE(ui.loadDocument(screen, idOf(std::format("ui/{}/document", screen))));
  }
}

inline void loadScreens(Ui& ui) {
  loadDocumentsOf(ui, Screens);
}

// The game's screens: the ones sharing the pause menu's panel, the ones with a look of their
// own and the ones the modern sheets scope.
inline void loadEveryScreen(Ui& ui) {
  loadDocumentsOf(ui, Screens);
  loadDocumentsOf(ui, PanelScreens);
  loadDocumentsOf(ui, OwnLookScreens);
  loadDocumentsOf(ui, ScopedScreens);
}

// Clicks an element with the mouse; whether the UI took the press and the release.
inline bool clickElement(Ui& ui, std::string_view document, std::string_view element) {
  const Ui::Point center = uitest::centerOf(ui, document, element);
  static_cast<void>(ui.handleEvent(platform::MouseMoved{.x = center.x, .y = center.y}));
  const bool down = ui.handleEvent(
      platform::MouseButtonChanged{.button = platform::MouseButton::Left, .down = true});
  const bool up = ui.handleEvent(
      platform::MouseButtonChanged{.button = platform::MouseButton::Left, .down = false});
  ui.update();
  return down && up;
}

// The colour of every screen's text, from its body.
inline std::vector<std::string> textColours(const Ui& ui) {
  std::vector<std::string> colours;
  colours.reserve(Screens.size());
  for (const std::string_view screen : Screens) {
    colours.push_back(ui.styleProperty(screen, "", "color"));
  }
  return colours;
}

inline std::vector<std::string> skinIds(const Ui& ui) {
  std::vector<std::string> ids;
  ids.reserve(RmlUiBackend::of(ui.backend()).skins().skins().size());
  for (const Skin& skin : RmlUiBackend::of(ui.backend()).skins().skins()) {
    ids.push_back(skin.id);
  }
  return ids;
}

// A skin of the tests' pack that lays the test screen out with its own document, keeping its ids
// and script.
inline constexpr std::string_view FramedSkin =
    "id: framed\nname: ui_skin.framed\nextends: modern\n"
    "screens:\n  test:\n    document: ui/skins/framed/test/document\n";
inline constexpr std::string_view TestDocument = "<rml><head><script src='logic.lua'/></head>"
                                                 "<body><p id='label'>own</p></body></rml>";
inline constexpr std::string_view FramedDocument =
    "<rml><head><script src='/ui/test/logic.lua'/></head>"
    "<body><div><p id='label'>framed</p></div></body></rml>";
inline constexpr std::string_view TestLogic = "function greet() ui.send('greeted') end\n";

// The test screen with its script, and the framed skin's document for it.
inline void addFramedTestScreen(Content& content) {
  content.add("ui/test/document.rml", TestDocument);
  content.add("ui/test/logic.lua", TestLogic);
  content.add("ui/skins/framed/skin.yaml", FramedSkin);
  content.add("ui/skins/framed/test/document.rml", FramedDocument);
}

// The warnings logged since it was made.
class WarningCapture {
public:
  [[nodiscard]] bool has(std::string_view text) const {
    return std::ranges::any_of(all(),
                               [text](const std::string& line) { return line.contains(text); });
  }

  [[nodiscard]] std::vector<std::string> all() const {
    std::vector<std::string> warnings;
    for (const std::string& line : tail_->lines()) {
      if (line.starts_with(Prefix)) {
        warnings.push_back(line.substr(Prefix.size()));
      }
    }
    return warnings;
  }

private:
  static constexpr std::size_t Kept = 4096;
  static constexpr std::string_view Prefix = "[warning] ";
  std::shared_ptr<core::LogRing> tail_ = core::keepLogTail(Kept);
};

// The packs mounted, the game's texts in a language and a UI over them.
struct SkinnedUi {
  localization::Catalog texts;
  std::unique_ptr<Ui> ui;

  explicit SkinnedUi(Content& content, std::string_view language = "en")
      : texts{catalogIn(content.mount(), language)}, ui{createUi(*content.files, texts)} {}
};

// A SkinnedUi that keeps the warnings logged from before the UI is made.
struct WatchedUi {
  localization::Catalog texts;
  WarningCapture warnings;
  std::unique_ptr<Ui> ui;

  explicit WatchedUi(Content& content, std::string_view language = "en")
      : texts{catalogIn(content.mount(), language)}, ui{createUi(*content.files, texts)} {}
};

} // namespace dwe::ui::skintest
