#pragma once

#include <CommandId.hpp>
#include <dwe/ui/ui.hpp>

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include "core/settings/UserSettings.hpp"

namespace dwe::app {

// The skin the UI starts with: --ui-skin when given, else the saved setting, else nothing, which
// keeps the packs' default (ui/ui_skin.yaml). The UI checks that the packs offer it. A saved skin
// the game pack no longer has starts as the one that replaced it (legacy: original).
std::optional<std::string> startUiSkin(const std::optional<std::string>& commandLine,
                                       const std::optional<std::string>& saved);

// The command the boot's skin picker (ui/skin_picker) sends as its cursor moves: the skin is shown,
// not saved, until the player confirms one with the ui_skin command.
inline constexpr std::string_view UiSkinPreviewCommand =
    contract::commandName(contract::CommandId::UiSkinPreview);

// The boot's box that asks the UI skin, and the command it sends once one is confirmed (its ui_skin
// command, sent first, saved it).
inline constexpr std::string_view SkinPickerDocument = "skin_picker";
inline constexpr std::string_view SkinPickerDoneCommand =
    contract::commandName(contract::CommandId::SkinPickerDone);
// The command the main menu sends for the picker when the title starts at "Press Start" and the
// skin is still to be asked (title.skin_first): once the language box closes, or at once without
// one.
inline constexpr std::string_view SkinPickerAskCommand =
    contract::commandName(contract::CommandId::TitleSkinPicker);

// Whether the title asks the player's skin on this boot (ui/skin_picker, after the language box,
// before the "Press Start" screen): until the player has chosen one, when --ui-skin does not name
// one and the packs offer more than one. The options page changes it later.
[[nodiscard]] bool asksUiSkin(const std::optional<std::string>& commandLine,
                              const std::optional<std::string>& saved, std::size_t offered);

// Changes the player's skin while the game runs: the UI, the published setting and the saved
// setting.
class UiSkinChanger {
public:
  // settingsFile is where the choice is saved; nothing for runs that must not touch the user's
  // settings (autotests). Everything given must outlive the changer.
  UiSkinChanger(ui::Ui& ui, UserSettings& settings,
                std::optional<std::filesystem::path> settingsFile);

  // Switches to a skin the packs offer, by its id; any other id is logged and changes nothing.
  void change(std::string_view id);
  // Shows a skin the packs offer and publishes it, without saving it (UiSkinPreviewCommand); false,
  // logged, for any other id.
  bool preview(std::string_view id);

private:
  ui::Ui* ui_;
  UserSettings* settings_;
  std::optional<std::filesystem::path> settingsFile_;
};

// A step of the title on the boots before a skin is chosen (an addition): the skin picker, right
// after the language box (or, without one, before the "Press Start" screen), until a skin is
// confirmed; asked once a run, so the title shown again later in it goes straight on.
class SkinPickerStep {
public:
  explicit SkinPickerStep(bool asks) : asks_{asks} {}

  // Whether the skin is still to be asked, which the main menu reads as title.skin_first.
  [[nodiscard]] bool asks() const { return asks_; }
  // Shows the picker while the skin is still to be asked; false when it is not, and the title goes
  // on.
  bool show(ui::Ui& ui) const;
  // Hides it on its done command, for the title to go on; false for any other command.
  bool handle(const ui::UiCommand& command, ui::Ui& ui);
  void hide(ui::Ui& ui) const;

private:
  bool asks_;
};

// Puts on the skin the run starts with, before the documents load, and publishes the one shown as
// the ui_skin setting. A start skin the packs do not offer is logged and the packs' default stays.
void applyStartUiSkin(ui::Ui& ui, const std::optional<std::string>& skin);

} // namespace dwe::app
