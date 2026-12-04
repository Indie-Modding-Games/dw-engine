#pragma once

#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/error.hpp>
#include <dwe/ui/skin_catalog.hpp>

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "skin_styler.hpp"

namespace dwe::ui {

struct UiCore;

// The skins and the one the documents wear, with what the catalog was read from (for hot reload of
// skin.yaml) and the skin's sprite sheet images not yet loaded ahead (warmOne).
struct SkinState {
  explicit SkinState(const assets::VirtualFileSystem& files) : styler{files, skins} {}

  SkinCatalog skins;
  SkinStyler styler;
  std::size_t sources = 0;
  std::vector<std::string> warming;
  // When hot reload last looked at the files, in seconds.
  double lastReloadCheck = 0.0;
};

// A skin's id; empty for none.
[[nodiscard]] std::string_view skinIdOf(const Skin* skin);
// Switches to a skin: every document takes its look. The documents the skin lays out with another
// document are loaded first, hidden; if one cannot load, none of them is kept, the UI goes back to
// the skin it had and the switch fails. Until then no document has changed, so going back cannot
// fail and nothing is loaded or shown twice.
core::Result<void> setSkin(UiCore& ui, std::string_view id);
// Smoothing on or off for the sheets that let it: their images change name (the reference's upscale
// option), so every document takes the new sprite sheets and RmlUi loads the images again.
void setSmoothPictures(UiCore& ui, bool smooth);
// The loaded documents the skin puts classes on that it does not know (SkinStyler).
[[nodiscard]] std::vector<std::string> checkSkinDocuments(const UiCore& ui);
// Installs the current skin's mouse cursor through the app's hook: reads and decodes the skin's
// cursor image, or reports none so the system arrow shows. No-op when the app gave no hook.
void applyCursor(UiCore& ui);
// Loads one of the skin's sprite sheet images ahead of its first use, a frame each: one loaded
// where a screen first draws it (the battle's opening banner) stalls that frame.
void warmOne(UiCore& ui);

} // namespace dwe::ui
