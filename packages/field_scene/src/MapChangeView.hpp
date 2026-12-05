#pragma once

#include <UiFrame.hpp>

#include <string>
#include <string_view>

namespace dwe::app {

class FieldFeature;

// The UI settings the game publishes for the HUD on a map change: how much the fade takes away (0
// to 1), and the text key of the name of the map it goes to while the original shows it (empty
// otherwise).
inline constexpr std::string_view ScreenFadeSetting = "screen_fade";
inline constexpr std::string_view MapTitleKeySetting = "map_title_key";

// Tells the HUD what the map change shows: how much the fade takes away and the key of the map name
// it shows, which the HUD writes in the player's language.
class MapChangeView {
public:
  explicit MapChangeView(ui::UiFrame& ui) : ui_(&ui) {
    ui_->setSetting(ScreenFadeSetting, fade_);
    ui_->setSetting(MapTitleKeySetting, titleKey_);
  }

  // Publishes the field's fade and map name key when they changed.
  void show(const FieldFeature& scene, float fade);

private:
  void showFade(double fade);
  void showTitleKey(std::string titleKey);

  ui::UiFrame* ui_;
  double fade_ = 0.0;
  std::string titleKey_;
};

} // namespace dwe::app
