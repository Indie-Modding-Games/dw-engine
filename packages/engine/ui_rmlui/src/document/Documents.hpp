#pragma once

#include <UiBackend.hpp>
#include <UiHostLog.hpp>
#include <UiNavigation.hpp>

#include <cstddef>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "document/Document.hpp"
#include "scripting/ScriptedDocument.hpp"

namespace dwe::ui {

// The documents the UI loaded, the modal ones open in the order they were opened, and the
// document each screen shows when the active UI is not the default one (Ui::mapScreen).
struct Documents {
  explicit Documents(const HostLog& hostLog) : log{&hostLog} {}

  const HostLog* log;
  DocumentMap entries;
  std::vector<std::string> modalStack;
  std::map<std::string, std::string, std::less<>> screens;

  // The document that shows a screen: the one the active UI maps it to, otherwise the document of
  // that name, as the default UI names its documents after its screens.
  [[nodiscard]] std::string_view documentOf(std::string_view screen) const;
  Document* find(std::string_view name);
  [[nodiscard]] const Document* find(std::string_view name) const;
  Document* findScreen(std::string_view screen) { return find(documentOf(screen)); }
  [[nodiscard]] const Document* findScreen(std::string_view screen) const {
    return find(documentOf(screen));
  }
  Document* topModal() { return modalStack.empty() ? nullptr : find(modalStack.back()); }
  [[nodiscard]] std::vector<std::string> names() const;

  // A modal document takes the navigation: the directions held when it opens do not repeat into it.
  void show(std::string_view screen, bool modal, const UiArguments& arguments,
            Navigation& navigation);
  void hide(std::string_view screen);
  [[nodiscard]] bool isVisible(std::string_view screen) const;
  // Runs the event's handlers of every document; returns how many ran.
  std::size_t fireEvent(std::string_view event, UiArguments table);

  template <typename Function>
  void forEachVisible(Function function) {
    for (auto& [name, document] : entries) {
      if (document.element->IsVisible()) {
        function(document);
      }
    }
  }
};

} // namespace dwe::ui
