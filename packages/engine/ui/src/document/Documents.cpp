#include "document/Documents.hpp"

#include <dwe/core/log.hpp>

#include <RmlUi/Core/ElementDocument.h>

#include <algorithm>
#include <utility>

namespace dwe::ui {

std::string_view Documents::documentOf(std::string_view screen) const {
  auto found = screens.find(screen);
  return found == screens.end() ? screen : std::string_view{found->second};
}

Document* Documents::find(std::string_view name) {
  auto found = entries.find(name);
  return found == entries.end() ? nullptr : &found->second;
}

const Document* Documents::find(std::string_view name) const {
  auto found = entries.find(name);
  return found == entries.end() ? nullptr : &found->second;
}

std::vector<std::string> Documents::names() const {
  std::vector<std::string> loaded;
  loaded.reserve(entries.size());
  for (const auto& [name, document] : entries) {
    loaded.push_back(name);
  }
  return loaded;
}

void Documents::show(std::string_view screen, bool modal, const UiArguments& arguments,
                     Navigation& navigation) {
  const std::string_view name = documentOf(screen);
  Document* document = find(name);
  if (document == nullptr) {
    core::logWarning("ui: no document named {}", name);
    return;
  }
  if (document->element->IsVisible()) {
    return;
  }
  document->element->Show(modal ? Rml::ModalFlag::Modal : Rml::ModalFlag::None,
                          Rml::FocusFlag::Auto);
  if (modal) {
    modalStack.emplace_back(name);
    navigation.reset();
  }
  document->element->callHandler("on_show", arguments);
}

void Documents::hide(std::string_view screen) {
  const std::string_view name = documentOf(screen);
  Document* document = find(name);
  // Always drop the name from the modal stack, even if the document was already hidden (closed by
  // another path), so Ui::capturesInput() does not stay true forever.
  std::erase(modalStack, name);
  if (document == nullptr || !document->element->IsVisible()) {
    return;
  }
  document->element->Hide();
  document->element->callHandler("on_hide");
}

bool Documents::isVisible(std::string_view screen) const {
  const Document* document = findScreen(screen);
  return document != nullptr && document->element->IsVisible();
}

std::size_t Documents::fireEvent(std::string_view event, UiArguments table) {
  table.insert_or_assign("version", 1.0);
  std::size_t ran = 0;
  for (auto& [name, document] : entries) {
    ran += document.element->fireHook(event, table);
  }
  return ran;
}

} // namespace dwe::ui
