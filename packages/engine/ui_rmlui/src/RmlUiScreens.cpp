#include <format>
#include <span>
#include <string>
#include <string_view>

#include "RmlUiCalls.hpp"
#include "UiCore.hpp"
#include "document/DocumentLoader.hpp"
#include "document/HotReload.hpp"
#include "scripting/ScriptedDocument.hpp"

namespace dwe::ui {

core::Result<void> RmlUiScreens::loadDocument(std::string_view name,
                                              const assets::AssetId& document) {
  return ui::loadDocument(core_, name, document);
}

void RmlUiScreens::showScreen(std::string_view screen, bool modal, const UiArguments& arguments) {
  ui::showScreen(core_, screen, modal, arguments);
}

void RmlUiScreens::hideScreen(std::string_view screen) {
  core_.documents.hide(screen);
}

void RmlUiScreens::mapScreen(std::string_view screen, std::string_view document) {
  if (document.empty() || document == screen) {
    core_.documents.screens.erase(std::string{screen});
  } else {
    core_.documents.screens.insert_or_assign(std::string{screen}, std::string{document});
  }
}

void RmlUiScreens::clearScreenMap() {
  core_.documents.screens.clear();
}

std::string_view RmlUiScreens::screenDocument(std::string_view screen) const {
  return core_.documents.documentOf(screen);
}

bool RmlUiScreens::isScreenOpen(std::string_view screen) const {
  return core_.documents.isVisible(screen);
}

void RmlUiScreens::setMenuDocument(std::string_view name) {
  core_.menu.menuDocument = name;
}

void RmlUiScreens::setMenuShut(bool shut) {
  core_.menu.menuShut = shut;
}

void RmlUiScreens::reloadChanged() {
  ui::reloadChanged(core_);
}

core::Result<void> RmlUiScreens::callScript(std::string_view document, std::string_view function,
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
