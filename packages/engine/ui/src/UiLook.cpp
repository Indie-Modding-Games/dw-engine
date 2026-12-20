#include <UiLook.hpp>
#include <UiRendererGfx.hpp>

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::ui {

void UiLook::resize(int width, int height) {
  calls_.resize(width, height);
}

void UiLook::setScale(float scale) {
  calls_.setScale(scale);
}

float UiLook::scale() const {
  return calls_.scale();
}

float UiLook::dpRatio() const {
  return calls_.dpRatio();
}

void UiLook::setTextFont(TextFont font) {
  calls_.setTextFont(font);
}

TextFont UiLook::textFont() const {
  return calls_.textFont();
}

bool UiLook::fontsDraw(std::string_view text) const {
  return calls_.fontsDraw(text);
}

std::string_view UiLook::language() const {
  return calls_.language();
}

void UiLook::refreshTexts() {
  calls_.refreshTexts();
}

std::vector<std::string> UiLook::offeredSkins() const {
  return calls_.offeredSkins();
}

core::Result<void> UiLook::setSkin(std::string_view id) {
  return calls_.setSkin(id);
}

std::string_view UiLook::skin() const {
  return calls_.skin();
}

std::vector<std::string> UiLook::checkSkinDocuments() const {
  return calls_.checkSkinDocuments();
}

void UiLook::setSmoothPictures(bool smooth) {
  calls_.setSmoothPictures(smooth);
}

void UiLook::setUpscaleCache(std::shared_ptr<const render::UpscaleCache> cache) {
  gfx_.setUpscaleCache(std::move(cache));
}

} // namespace dwe::ui
