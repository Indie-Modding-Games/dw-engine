#include <CoreLog.hpp>
#include <UiLook.hpp>

#include <RmlUi/Core/Core.h>

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "UiCore.hpp"
#include "document/DpScale.hpp"
#include "document/SkinSwitch.hpp"
#include "document/TextKeys.hpp"

namespace dwe::ui {

void UiLook::resize(int width, int height) {
  applySize(core_, width, height);
}

void UiLook::setScale(float scale) {
  const std::optional<float> valid = validScale(scale);
  if (!valid) {
    core::logWarning("ui: ignored a UI scale that is not a number");
    return;
  }
  core_.desc.scale = *valid;
  applySize(core_, core_.desc.width, core_.desc.height);
}

float UiLook::scale() const {
  return core_.desc.scale;
}

float UiLook::dpRatio() const {
  return core_.rml.context->GetDensityIndependentPixelRatio();
}

void UiLook::setTextFont(TextFont font) {
  if (font != textFont()) {
    core_.layout.wholeWords.measureAgain();
  }
  core_.rml.fonts.setTextFont(font);
}

TextFont UiLook::textFont() const {
  return core_.rml.fonts.textFont();
}

bool UiLook::fontsDraw(std::string_view text) const {
  return core_.rml.fonts.covers(text);
}

std::string_view UiLook::language() const {
  const localization::Catalog* texts = core_.texts.catalog;
  return texts != nullptr ? std::string_view{texts->language()} : std::string_view{};
}

void UiLook::refreshTexts() {
  const localization::Catalog& texts = *core_.texts.catalog;
  if (core_.rml.fonts.setLanguage(texts.language())) {
    Rml::ReleaseFontResources();
  }
  for (auto& [name, document] : core_.documents.entries) {
    applyLanguage(*document.element, texts);
    core_.minimap.showName(*document.element, texts, core_.layout.wholeWords);
  }
  core_.documents.forEachVisible(
      [](Document& document) { document.element->callHandler(LanguageHandler); });
}

const SkinCatalog& UiLook::skins() const {
  return core_.look.skins;
}

core::Result<void> UiLook::setSkin(std::string_view id) {
  if (id != skin()) {
    core_.layout.wholeWords.measureAgain();
  }
  return ui::setSkin(core_, id);
}

std::string_view UiLook::skin() const {
  return skinIdOf(core_.look.styler.skin());
}

std::vector<std::string> UiLook::checkSkinDocuments() const {
  return ui::checkSkinDocuments(core_);
}

void UiLook::setSmoothPictures(bool smooth) {
  ui::setSmoothPictures(core_, smooth);
}

void UiLook::setUpscaleCache(std::shared_ptr<const render::UpscaleCache> cache) {
  core_.rml.render.setUpscaleCache(std::move(cache));
}

} // namespace dwe::ui
