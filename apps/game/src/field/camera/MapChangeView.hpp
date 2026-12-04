#pragma once

#include <dwe/ui/ui.hpp>

#include <string>

#include "common.hpp"

namespace dwe::app {

class FieldFeature;

// Tells the HUD what the map change shows: how much the fade takes away and the key of the map name
// it shows, which the HUD writes in the player's language.
class MapChangeView {
public:
  explicit MapChangeView(ui::Ui& ui) : ui_(&ui) {
    ui_->setSetting(ScreenFadeSetting, fade_);
    ui_->setSetting(MapTitleKeySetting, titleKey_);
  }

  // Publishes the field's fade and map name key when they changed.
  void show(const FieldFeature& scene, float fade);

private:
  void showFade(double fade);
  void showTitleKey(std::string titleKey);

  ui::Ui* ui_;
  double fade_ = 0.0;
  std::string titleKey_;
};

} // namespace dwe::app
