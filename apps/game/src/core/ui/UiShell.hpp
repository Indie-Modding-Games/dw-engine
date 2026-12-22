#pragma once

#include <MapChangeView.hpp>
#include <Ui.hpp>
#include <UiBackendChoice.hpp>

#include <expected>
#include <memory>
#include <optional>
#include <span>

#include "core/skins/UiAddonSetting.hpp"
#include "core/skins/UiSkinSetting.hpp"
#include "core/ui/UiBackends.hpp"
#include "core/ui/UiStage.hpp"
#include "game_audio.hpp"
#include "language.hpp"
#include "text_font_setting.hpp"

namespace dwe::platform {
class Platform;
}

namespace dwe::audio {
class Audio;
}

namespace dwe::app {

class Autotest;
struct Options;
struct UserConfig;

// The UI and what changes its looks: the skin, the addons, the language and the text font, its
// menus' sounds and the map change's fade and name it shows.
class UiShell {
public:
  struct Start {
    platform::Platform& platform;
    UiStage stage;
    const Options& options;
    UserConfig& config;
    audio::Audio& sound;
    const Autotest* autotest = nullptr;
    // The first one is the built-in default.
    std::span<const ui::LinkedBackend> backends = linkedUiBackends();
  };

  // Creates the UI with the skin and the documents, its addons and its language.
  std::expected<void, int> create(const Start& start);
  // The text font, the map change's view and the developer assets' banner, once the options are
  // published.
  std::expected<void, int> finish(const Start& start);

  [[nodiscard]] ui::Ui& ui() { return *ui_; }
  [[nodiscard]] UiSkinChanger& skin() { return *skin_; }
  [[nodiscard]] UiAddonChanger& addons() { return *addons_; }
  [[nodiscard]] LanguageChanger& language() { return *language_; }
  [[nodiscard]] TextFontChanger& textFont() { return *textFont_; }
  [[nodiscard]] MenuSounds& menuSounds() { return *menuSounds_; }
  [[nodiscard]] MapChangeView& mapChange() { return *mapChange_; }
  void close() { ui_.reset(); }

private:
  std::expected<void, int> open(const Start& start);

  std::unique_ptr<ui::Ui> ui_;
  std::optional<UiSkinChanger> skin_;
  std::optional<UiAddonChanger> addons_;
  std::optional<LanguageChanger> language_;
  std::optional<MenuSounds> menuSounds_;
  std::optional<TextFontChanger> textFont_;
  std::optional<MapChangeView> mapChange_;
};

} // namespace dwe::app
