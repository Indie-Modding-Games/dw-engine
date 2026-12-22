#include <UiScreens.hpp>

#include <span>
#include <string>
#include <string_view>

namespace dwe::ui {

bool UiScreens::takesDocuments() const {
  return calls_.takesDocuments();
}

core::Result<void> UiScreens::loadDocument(std::string_view name, const assets::AssetId& document) {
  return calls_.loadDocument(name, document);
}

void UiScreens::show(std::string_view name, bool modal, const UiArguments& arguments) {
  calls_.showScreen(name, modal, arguments);
}

void UiScreens::hide(std::string_view name) {
  calls_.hideScreen(name);
}

bool UiScreens::isVisible(std::string_view name) const {
  return calls_.isScreenOpen(name);
}

void UiScreens::mapScreen(std::string_view screen, std::string_view document) {
  calls_.mapScreen(screen, document);
}

void UiScreens::clearScreenMap() {
  calls_.clearScreenMap();
}

std::string_view UiScreens::screenDocument(std::string_view screen) const {
  return calls_.screenDocument(screen);
}

void UiScreens::requestScreen(std::string_view screen, bool modal, const UiArguments& arguments) {
  calls_.showScreen(screen, modal, arguments);
}

void UiScreens::closeScreen(std::string_view screen) {
  calls_.hideScreen(screen);
}

bool UiScreens::isScreenOpen(std::string_view screen) const {
  return calls_.isScreenOpen(screen);
}

void UiScreens::setMenuDocument(std::string_view name) {
  calls_.setMenuDocument(name);
}

void UiScreens::setMenuShut(bool shut) {
  calls_.setMenuShut(shut);
}

void UiScreens::reloadChanged() {
  calls_.reloadChanged();
}

core::Result<void> UiScreens::callScript(std::string_view document, std::string_view function,
                                         std::span<const std::string> arguments) {
  return calls_.callScript(document, function, arguments);
}

} // namespace dwe::ui
