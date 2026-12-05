#pragma once

#include <AssetsImage.hpp>
#include <LocalizationCatalog.hpp>
#include <ScriptVm.hpp>
#include <VirtualFileSystem.hpp>

#include <cstdint>
#include <functional>
#include <optional>

namespace dwe::ui {

// The mouse cursor a skin asks the app to install: an RGBA image (the same layout as assets::Image)
// and the click point (hotX, hotY) from its top-left corner, in image pixels. The app turns it into
// a system cursor; nothing (nullopt) means the skin lets the OS arrow show.
struct UiCursor {
  assets::Image image;
  std::uint32_t hotX = 0;
  std::uint32_t hotY = 0;
};

// Draws the UI's geometry. The headless UI (tests, tools) draws nothing; the game passes one built
// on render.
class UiRenderer;

struct UiDesc {
  // Where documents, styles, scripts and fonts are read from, by asset id. Must outlive the UI.
  const assets::VirtualFileSystem* files = nullptr;
  // Draws the UI; nullptr for a UI that only lays out (tests). Must outlive the UI.
  UiRenderer* renderer = nullptr;
  // The player-facing texts in the player's language. Must outlive the UI. When null, the UI reads
  // the packs' English texts itself (tests, tools).
  const localization::Catalog* texts = nullptr;
  // The size of the area the UI covers, in pixels.
  int width = 1280;
  int height = 720;
  // The player's UI scale option, 1 = the default size; see Ui::setScale.
  float scale = 1.0F;
  // Re-reads documents, styles and scripts when their files change (development builds).
  bool hotReload = false;
  // Seconds from a monotonic clock, for animations and transitions; a steady clock when empty.
  std::function<double()> clock;
  // What the documents' scripts may use. A call from the UI and everything it causes (handlers of
  // the elements it clicks, documents it shows) share one instruction budget.
  script::ScriptLimits scripts;
  // Called whenever the current skin changes (once with the starting skin, then on every
  // Ui::setSkin) with the cursor that skin shows, or nullopt for the system arrow. The app turns
  // the image into a system cursor. When unset, the UI changes no cursor.
  std::function<void(std::optional<UiCursor> cursor)> cursor;
};

} // namespace dwe::ui
