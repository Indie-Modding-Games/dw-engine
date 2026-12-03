#include <dwe/assets/file_system.hpp>
#include <dwe/assets/image.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/input/action_map.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/localization/catalog.hpp>
#include <dwe/test_support/temp_folder.hpp>
#include <dwe/ui/skin.hpp>
#include <dwe/ui/ui.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "SkinTestContent.hpp"
#include "common.hpp"
#include "core/settings/UserSettings.hpp"
#include "core/skins/UiSkinSetting.hpp"
#include "language.hpp"

namespace dwe::app {
namespace {

using testing::Content;
using testing::DiscArt;

// TitleScreen's part of the title on a boot, over the main menu and the skin picker: the menu at
// "Press Start" (showMenu), which asks for the picker (SkinPickerAskCommand) after its language
// box, and back at "Press Start" once a skin is confirmed.
struct BootTitle {
  BootTitle(Content& content, UiSkinChanger& changer, LanguageChanger& language, bool asks)
      : content{content}, changer{changer}, language{language}, picker{asks} {}

  Content& content;
  UiSkinChanger& changer;
  LanguageChanger& language;
  SkinPickerStep picker;
  input::InputState input{input::defaultActionMap()};
  std::vector<std::string> sent;

  void showMenu(bool afterSkinPicker) const {
    content.ui->setSetting("title.boot", true);
    content.ui->setSetting("title.skin_first", picker.asks());
    content.ui->setSetting("title.after_skin_picker", afterSkinPicker);
    content.ui->show(MainMenuDocument, true);
  }

  // The commands sent since the last frames, as the game takes them between frames; the language
  // and the skin's are applied as the game applies them.
  void apply() {
    for (const ui::UiCommand& command : content.ui->takeCommands()) {
      sent.push_back(command.name);
      if (command.name == SkinPickerAskCommand) {
        if (picker.show(*content.ui)) {
          content.ui->hide(MainMenuDocument);
        } else {
          showMenu(true);
        }
      } else if (command.name == LanguageCommand) {
        language.change(std::get<std::string>(command.value));
      } else if (command.name == UiSkinPreviewCommand) {
        CHECK(changer.preview(std::get<std::string>(command.value)));
      } else if (command.name == ui::UiSkinSetting) {
        changer.change(std::get<std::string>(command.value));
      } else if (picker.handle(command, *content.ui)) {
        showMenu(true);
      }
    }
  }

  // A second of frames at 60 a second, enough for the menu's fades (40 frames).
  void second() {
    for (int frame = 0; frame < 60; ++frame) {
      content.ui->tick(input, 1.0 / 60.0);
      input.endTick();
      content.ui->update();
      apply();
    }
  }

  [[nodiscard]] bool sentCommand(std::string_view name) const {
    return std::ranges::find(sent, name) != sent.end();
  }
};

// The row of a language in the language box, as "pick_language" takes it.
std::string languageRow(const Content& content, std::string_view language) {
  const auto languages = content.texts->languages();
  const auto found = std::ranges::find(languages, language);
  REQUIRE(found != languages.end());
  return std::to_string(std::distance(languages.begin(), found) + 1);
}

void pickSpanish(Content& content, BootTitle& title) {
  // Choosing Spanish fades out to the picker, titled and hinted in Spanish.
  REQUIRE(content.ui->callScript(MainMenuDocument, "pick_language",
                                 std::vector<std::string>{"", languageRow(content, "es")}));
  title.second();
  CHECK(title.sentCommand(SkinPickerAskCommand));
  CHECK(content.ui->isVisible(SkinPickerDocument));
  CHECK_FALSE(content.ui->isVisible(MainMenuDocument));
  CHECK(content.ui->elementText(SkinPickerDocument, "title") == "Interfaz");
  // The cursor starts on the skin shown, the packs' default, and the game pack's three offered
  // skins each have a row (the hidden modern base has none).
  CHECK(content.ui->focusedElementId(SkinPickerDocument) == "skin-" + content.rowOf("original"));
  for (const std::string_view skin : {"original", "devvago", "pixel"}) {
    CAPTURE(skin);
    CHECK(content.ui->elementShown(SkinPickerDocument, "skin-" + content.rowOf(skin)));
  }
  const auto offered = content.ui->skins().offered();
  CHECK(std::ranges::find(offered, "modern") == offered.end());
}

void previewPixel(Content& content, BootTitle& title, const std::filesystem::path& file) {
  // Moving the cursor puts a skin on at once, without saving it. The modern skin is hidden, so
  // the test moves to one of the three offered ones, `pixel`.
  REQUIRE(content.ui->callScript(SkinPickerDocument, "skin_focus",
                                 std::vector<std::string>{content.rowOf("pixel")}));
  title.apply();
  content.ui->update();
  CHECK(content.ui->skin() == "pixel");
  CHECK(content.published() == ui::UiValue{std::string{"pixel"}});
  CHECK(content.ui->isVisible(SkinPickerDocument));
  CHECK_FALSE(loadUserSettings(file).uiSkin.has_value());
}

void confirmOriginal(Content& content, BootTitle& title, const std::filesystem::path& file) {
  // Cancel does nothing; confirming one saves it, and the title goes on to "Press Start" without
  // asking the language again.
  REQUIRE(content.ui->callScript(SkinPickerDocument, "on_action",
                                 std::vector<std::string>{"", "cancel"}));
  CHECK(content.ui->takeCommands().empty());
  CHECK(content.ui->isVisible(SkinPickerDocument));
  REQUIRE(content.ui->callScript(SkinPickerDocument, "choose",
                                 std::vector<std::string>{content.rowOf("original")}));
  title.second();
  CHECK_FALSE(content.ui->isVisible(SkinPickerDocument));
  CHECK(content.ui->isVisible(MainMenuDocument));
  CHECK_FALSE(content.ui->elementShown(MainMenuDocument, "language-box"));
  CHECK(content.ui->elementShown(MainMenuDocument, "press-start"));
  CHECK(content.ui->skin() == "original");
  CHECK(loadUserSettings(file).uiSkin == std::optional<std::string>{"original"});
}

void backAtTitle(Content& content, BootTitle& title) {
  // Both are chosen: back at the title later in the run, it goes straight to "Press Start".
  CHECK_FALSE(title.picker.asks());
  content.ui->hide(MainMenuDocument);
  title.sent.clear();
  title.showMenu(false);
  title.second();
  CHECK_FALSE(content.ui->elementShown(MainMenuDocument, "language-box"));
  CHECK_FALSE(title.sentCommand(SkinPickerAskCommand));
  CHECK_FALSE(content.ui->isVisible(SkinPickerDocument));
  CHECK(content.ui->elementShown(MainMenuDocument, "press-start"));
}

} // namespace

TEST_CASE("a boot asks the language, then the skin in that language, then Press Start") {
  const test_support::TempFolder folder;
  const std::filesystem::path file = folder.path() / "settings.yaml";
  {
    Content content{DiscArt::Extracted};
    UserSettings settings = loadUserSettings(file);
    applyStartUiSkin(*content.ui, startUiSkin(std::nullopt, settings.uiSkin));
    UiSkinChanger changer{*content.ui, settings, file};
    LanguageChanger language{*content.texts, *content.ui, settings, file};
    content.load(MainMenuDocument);
    content.load(SkinPickerDocument);
    content.ui->setSetting(LanguageFirstSetting, asksLanguage(std::nullopt, settings.language));
    BootTitle title{
        content, changer, language,
        asksUiSkin(std::nullopt, settings.uiSkin, content.ui->skins().offered().size())};
    title.showMenu(false);
    title.second();
    // The language box first, with no picker yet.
    CHECK(content.ui->isVisible(MainMenuDocument));
    CHECK(content.ui->elementShown(MainMenuDocument, "language-box"));
    CHECK_FALSE(content.ui->isVisible(SkinPickerDocument));
    CHECK_FALSE(title.sentCommand(SkinPickerAskCommand));

    pickSpanish(content, title);
    previewPixel(content, title, file);
    confirmOriginal(content, title, file);
    backAtTitle(content, title);
  }
  {
    // The next start has both saved and asks neither.
    Content next{DiscArt::Extracted};
    const UserSettings saved = loadUserSettings(file);
    CHECK(saved.language == std::optional<std::string>{"es"});
    CHECK(saved.uiSkin == std::optional<std::string>{"original"});
    CHECK_FALSE(asksLanguage(std::nullopt, saved.language));
    CHECK_FALSE(asksUiSkin(std::nullopt, saved.uiSkin, next.ui->skins().offered().size()));
  }
}

TEST_CASE("a boot with a saved language and skin goes straight to Press Start") {
  const test_support::TempFolder folder;
  const std::filesystem::path file = folder.path() / "settings.yaml";
  // Saved by an earlier run.
  saveUserSettings(file, UserSettings{.language = "es",
                                      .textFont = std::nullopt,
                                      .uiSkin = "pixel",
                                      .uiAddon = std::nullopt,
                                      .uiPlugins = std::nullopt,
                                      .minimap = std::nullopt});
  Content content{DiscArt::Extracted};
  UserSettings settings = loadUserSettings(file);
  applyStartUiSkin(*content.ui, startUiSkin(std::nullopt, settings.uiSkin));
  REQUIRE(content.ui->skin() == "pixel");
  UiSkinChanger changer{*content.ui, settings, file};
  LanguageChanger language{*content.texts, *content.ui, settings, file};
  content.load(MainMenuDocument);
  content.load(SkinPickerDocument);
  content.ui->setSetting(LanguageFirstSetting, asksLanguage(std::nullopt, settings.language));
  BootTitle title{content, changer, language,
                  asksUiSkin(std::nullopt, settings.uiSkin, content.ui->skins().offered().size())};
  CHECK_FALSE(title.picker.asks());
  title.showMenu(false);
  title.second();
  CHECK_FALSE(content.ui->elementShown(MainMenuDocument, "language-box"));
  CHECK_FALSE(content.ui->isVisible(SkinPickerDocument));
  CHECK_FALSE(title.sentCommand(SkinPickerAskCommand));
  CHECK(content.ui->elementShown(MainMenuDocument, "press-start"));
  CHECK(content.ui->skin() == "pixel");
}

TEST_CASE("without the language box, the boot's skin picker comes before Press Start") {
  const test_support::TempFolder folder;
  const std::filesystem::path file = folder.path() / "settings.yaml";
  Content content{DiscArt::Extracted};
  UserSettings settings = loadUserSettings(file);
  applyStartUiSkin(*content.ui, startUiSkin(std::nullopt, settings.uiSkin));
  UiSkinChanger changer{*content.ui, settings, file};
  LanguageChanger language{*content.texts, *content.ui, settings, file};
  content.load(MainMenuDocument);
  content.load(SkinPickerDocument);
  content.ui->setSetting(LanguageFirstSetting, false);
  BootTitle title{content, changer, language, true};
  title.showMenu(false);
  title.second();
  CHECK(content.ui->isVisible(SkinPickerDocument));
  CHECK_FALSE(content.ui->isVisible(MainMenuDocument));
  CHECK(content.ui->elementText(SkinPickerDocument, "title") == "Interface");
  REQUIRE(content.ui->callScript(SkinPickerDocument, "choose",
                                 std::vector<std::string>{content.rowOf("original")}));
  title.second();
  CHECK_FALSE(content.ui->isVisible(SkinPickerDocument));
  CHECK(content.ui->elementShown(MainMenuDocument, "press-start"));
}

} // namespace dwe::app
