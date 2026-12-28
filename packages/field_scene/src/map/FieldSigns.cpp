#include "map/FieldSigns.hpp"

#include <LocalizationCatalog.hpp>
#include <MapImages.hpp>
#include <SignsSignPainter.hpp>

#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "scene/FieldCore.hpp"

namespace dwe::app {

std::string FieldSigns::signsKey() const {
  const localization::Catalog* catalog = localization::catalogInUse();
  if (catalog == nullptr) {
    return "original";
  }
  return std::format("{}|{}|{}", state_.translatedSigns, catalog->language(), catalog->revision());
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
  std::vector<std::pair<std::string, assets::Image>> pictures;
  if (!state_.words.signs.empty()) {
    pictures.emplace_back(signs::WordsPicture, paintWords());
  }
  core_.mapRenderer->updateImages(images, pictures);
}

assets::Image FieldSigns::paintWords() {
  const localization::Catalog* catalog = localization::catalogInUse();
  const auto text = [catalog](std::string_view key) {
    return catalog == nullptr ? std::string{key} : catalog->text(key);
  };
  return signs::paintWords(
      state_.words.signs,
      state_.signs.resources(catalog == nullptr ? "" : catalog->language(), text),
      state_.wordsGround);
}

void FieldSigns::enterSigns(const std::string& mapId, render::MapSceneData& scene) {
  state_.signsMap = mapId;
  state_.signsOriginal = scene.images;
  state_.signsObjects = scene.document.objects.value_or(assets::MapObjects{});
  state_.signsKey = signsKey();
  paintSigns(scene.images);
  state_.words = {};
  state_.wordsGround = {};
  if (scene.renewed && scene.layers) {
    state_.words = state_.signs.words(mapId);
  }
  if (!state_.words.signs.empty()) {
    state_.wordsGround = signs::wordsGroundOf(*scene.layers);
    signs::addWords(*scene.layers, state_.words.signs, paintWords());
  }
}

} // namespace dwe::app
