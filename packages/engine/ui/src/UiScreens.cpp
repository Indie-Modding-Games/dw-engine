#include <UiScreens.hpp>

#include <format>
#include <span>
#include <string>
#include <string_view>

#include "UiCore.hpp"
#include "document/DocumentLoader.hpp"
#include "document/HotReload.hpp"
#include "scripting/ScriptedDocument.hpp"

namespace dwe::ui {

core::Result<void> UiScreens::loadDocument(std::string_view name, const assets::AssetId& document) {
  return ui::loadDocument(core_, name, document);
}

void UiScreens::show(std::string_view name, bool modal, const UiArguments& arguments) {
  showScreen(core_, name, modal, arguments);
}

void UiScreens::hide(std::string_view name) {
  core_.documents.hide(name);
}

bool UiScreens::isVisible(std::string_view name) const {
  return core_.documents.isVisible(name);
}

void UiScreens::mapScreen(std::string_view screen, std::string_view document) {
  if (document.empty() || document == screen) {
    core_.documents.screens.erase(std::string{screen});
  } else {
    core_.documents.screens.insert_or_assign(std::string{screen}, std::string{document});
  }
}

void UiScreens::clearScreenMap() {
  core_.documents.screens.clear();
}

std::string_view UiScreens::screenDocument(std::string_view screen) const {
  return core_.documents.documentOf(screen);
}

void UiScreens::requestScreen(std::string_view screen, bool modal, const UiArguments& arguments) {
  showScreen(core_, screen, modal, arguments);
}

void UiScreens::closeScreen(std::string_view screen) {
  core_.documents.hide(screen);
}

bool UiScreens::isScreenOpen(std::string_view screen) const {
  return core_.documents.isVisible(screen);
}

void UiScreens::setMenuDocument(std::string_view name) {
  core_.menu.menuDocument = name;
}

void UiScreens::setMenuShut(bool shut) {
  core_.menu.menuShut = shut;
}

void UiScreens::reloadChanged() {
  ui::reloadChanged(core_);
}

core::Result<void> UiScreens::callScript(std::string_view document, std::string_view function,
                                         std::span<const std::string> arguments) {
  Document* found = core_.documents.findScreen(document);
  if (found == nullptr) {
    return core::fail(std::format("no document named {}", document));
  }
  const LuaCallee callee{
      .function = nullptr, .environment = &found->element->environment(), .name = function};
  auto result = core_.rml.scripting->call(callee, arguments);
  if (!result) {
    return std::unexpected{result.error()};
  }
  if (!result->called) {
    return core::fail(std::format("{} has no function {}", document, function));
  }
  return {};
}

} // namespace dwe::ui
