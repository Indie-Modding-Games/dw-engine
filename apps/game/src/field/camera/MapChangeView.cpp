#include "field/camera/MapChangeView.hpp"

#include <cmath>
#include <utility>

#include "common.hpp"
#include "field/FieldFeature.hpp"

namespace dwe::app {
namespace {

// Smaller changes of the map change's fade are not worth telling the UI.
constexpr double FadeEpsilon = 1e-4;

} // namespace

void MapChangeView::show(const FieldFeature& scene, float fade) {
  showFade(fade);
  const auto named = scene.field().transition().mapNameShown();
  showTitleKey(named ? scene.queries().nameKeyOf(*named) : std::string{});
}

void MapChangeView::showFade(double fade) {
  if (std::abs(fade - fade_) > FadeEpsilon) {
    fade_ = fade;
    ui_->setSetting(ScreenFadeSetting, fade_);
  }
}

void MapChangeView::showTitleKey(std::string titleKey) {
  if (titleKey != titleKey_) {
    titleKey_ = std::move(titleKey);
    ui_->setSetting(MapTitleKeySetting, titleKey_);
  }
}

} // namespace dwe::app
