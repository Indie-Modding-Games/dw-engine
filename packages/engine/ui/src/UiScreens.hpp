#pragma once

#include <AssetId.hpp>
#include <CoreError.hpp>
#include <UiBackendCalls.hpp>
#include <UiValue.hpp>

#include <span>
#include <string>
#include <string_view>

namespace dwe::ui {

// The calls UiScreens forwards to the backend (Backend::screens).
class ScreenCalls : public BackendCalls {
public:
  [[nodiscard]] virtual bool takesDocuments() const { return true; }
  virtual core::Result<void> loadDocument(std::string_view name,
                                          const assets::AssetId& document) = 0;
  virtual void showScreen(std::string_view screen, bool modal, const UiArguments& arguments) = 0;
  virtual void hideScreen(std::string_view screen) = 0;
  [[nodiscard]] virtual bool isScreenOpen(std::string_view screen) const = 0;
  virtual void mapScreen(std::string_view screen, std::string_view document) = 0;
  virtual void clearScreenMap() = 0;
  [[nodiscard]] virtual std::string_view screenDocument(std::string_view screen) const = 0;
  virtual void setMenuDocument(std::string_view name) = 0;
  virtual void setMenuShut(bool shut) = 0;
  virtual void reloadChanged() = 0;
  virtual core::Result<void> callScript(std::string_view document, std::string_view function,
                                        std::span<const std::string> arguments) = 0;
};

// The Ui's documents and the screens they show: loading, showing and hiding them, the menu the
// `menu` action opens, and their scripts.
class UiScreens {
public:
  // Whether the backend shows documents the game loads by name; one that draws its own screens does
  // not, and loading a document does nothing on it.
  [[nodiscard]] bool takesDocuments() const;
  // Loads a document (an .rml asset) under a name, hidden. Its <script> elements run in its own Lua
  // environment.
  core::Result<void> loadDocument(std::string_view name, const assets::AssetId& document);

  // Shows a loaded document. A modal one takes the input: the game must not see it while it is
  // shown. Its on_show handler gets the arguments as a table (empty when there are none). The name
  // is a screen's: the document the active UI maps it to (mapScreen) shows, or the one of that
  // name. Every call below that takes a document's name reads it the same way.
  void show(std::string_view name, bool modal = false, const UiArguments& arguments = {});
  void hide(std::string_view name);
  [[nodiscard]] bool isVisible(std::string_view name) const;

  // Screens: the game asks for a screen (pause_menu, hud...) and the active UI decides how it
  // shows. The default UI names its documents after the screens; a UI addon maps the screens it
  // covers to its own documents, and the rest keep the default UI's.
  void mapScreen(std::string_view screen, std::string_view document);
  // Every screen back to the default UI's document.
  void clearScreenMap();
  // The document that shows a screen now.
  [[nodiscard]] std::string_view screenDocument(std::string_view screen) const;
  // The same as show, hide and isVisible, by the screen's name.
  void requestScreen(std::string_view screen, bool modal = false,
                     const UiArguments& arguments = {});
  void closeScreen(std::string_view screen);
  [[nodiscard]] bool isScreenOpen(std::string_view screen) const;

  // The document the `menu` action opens, modal, when no other modal document is shown.
  void setMenuDocument(std::string_view name);
  // While shut, the `menu` action does not open the menu document: the game holds it (a map
  // change's fade, a script). Start still goes to the game.
  void setMenuShut(bool shut);

  // Re-reads the documents whose files changed, when hot reload is on. Cheap enough to call every
  // frame; it checks twice a second.
  void reloadChanged();

  // Calls a global function of a document's Lua environment with string arguments, for tests and
  // tools.
  core::Result<void> callScript(std::string_view document, std::string_view function,
                                std::span<const std::string> arguments = {});

protected:
  explicit UiScreens(ScreenCalls& calls) : calls_{calls} {}

private:
  ScreenCalls& calls_;
};

} // namespace dwe::ui
