#pragma once

#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/error.hpp>
#include <dwe/ui/text_font.hpp>

#include <memory>
#include <string_view>

#include "font_engine.hpp"
#include "render_bridge.hpp"

namespace dwe::ui {

// The UI's fonts: the faces under ui/fonts/ and the "original look" family, which is put over
// RmlUi's font engine once RmlUi starts. RmlUi shuts that engine down, so it outlives
// Rml::Shutdown.
class UiFonts {
public:
  // Loads every face under ui/fonts/ in the packs; fails when there is none.
  [[nodiscard]] static core::Result<void> loadFaces(const assets::VirtualFileSystem& files);
  // Without the family's description in the packs there is no such family; without the extracted
  // bitmap font, it draws with the modern font.
  [[nodiscard]] core::Result<void> install(const assets::VirtualFileSystem& files,
                                           RenderBridge& render);

  void setTextFont(TextFont font);
  [[nodiscard]] TextFont textFont() const;
  [[nodiscard]] bool covers(std::string_view text) const;
  void setDpRatio(float ratio);
  // True when the faces the language draws with changed.
  bool setLanguage(std::string_view language);

private:
  std::unique_ptr<FontEngine> engine_;
};

} // namespace dwe::ui
