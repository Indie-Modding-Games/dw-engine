#include "field/map/FieldSigns.hpp"

#include <dwe/assets/map_images.hpp>
#include <dwe/localization/catalog.hpp>
#include <dwe/signs/sign_painter.hpp>

#include <format>
#include <string>
#include <string_view>

#include "field/scene/FieldCore.hpp"

namespace dwe::app {

std::string FieldSigns::signsKey() const {
  const localization::Catalog* catalog = localization::catalogInUse();
  if (!state_.translatedSigns || catalog == nullptr) {
    return "original";
  }
  return std::format("{}|{}", catalog->language(), catalog->revision());
}

void FieldSigns::paintSigns(assets::MapImages& images) {
  const localization::Catalog* catalog = localization::catalogInUse();
  if (!state_.translatedSigns || catalog == nullptr) {
    return;
  }
  const signs::PaintedSigns& painted = state_.signs.painted(
      state_.signsOriginal, &state_.signsObjects, state_.signsMap, catalog->language(),
      catalog->revision(), [catalog](std::string_view key) { return catalog->text(key); });
  signs::applySignPatches(images, painted.patches, state_.signsObjects.sprites);
}

void FieldSigns::followSigns() {
  if (state_.signsMap.empty() || signsKey() == state_.signsKey) {
    return;
  }
  state_.signsKey = signsKey();
  assets::MapImages images = state_.signsOriginal;
  paintSigns(images);
  core_.mapRenderer->updateImages(images);
}

void FieldSigns::enterSigns(const std::string& mapId, render::MapSceneData& scene) {
  state_.signsMap = mapId;
  state_.signsOriginal = scene.images;
  state_.signsObjects = scene.document.objects.value_or(assets::MapObjects{});
  state_.signsKey = signsKey();
  paintSigns(scene.images);
}

} // namespace dwe::app
