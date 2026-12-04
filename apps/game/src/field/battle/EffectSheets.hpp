#pragma once

#include <dwe/assets/image.hpp>
#include <dwe/assets/indexed_image.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/error.hpp>
#include <dwe/game/battle/effect_runner.hpp>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace dwe::app {

struct FieldCore;

// A paletted image of the content as read: its indices, its _meta text and the CLUT row `palette`.
struct PalettedSheet {
  assets::IndexedImage indexed;
  std::string meta;
  std::vector<std::uint16_t> palette;
};
core::Result<PalettedSheet> readPalettedSheet(const assets::VirtualFileSystem& files,
                                              std::string_view image, std::int32_t palette);
// A paletted image of the content (its asset id without the extension)
// with a row of its CLUT (its _meta palettes) and the colours a script wrote over that row, its
// colours with STP at SemiTransparentAlpha.
core::Result<assets::Image>
effectSheetImage(const assets::VirtualFileSystem& files, const std::string& image,
                 std::int32_t palette, const game::battle::EffectPaletteRow* rewritten = nullptr);
// The row of `palettes` a script rewrote for that palette, or nothing.
const game::battle::EffectPaletteRow* rewrittenRow(const game::battle::EffectPalettes& palettes,
                                                   std::int32_t palette);

class EffectSheets {
public:
  explicit EffectSheets(FieldCore& core) : core_(core) {}
  std::optional<std::size_t> effectTexture(const std::string& move, std::int32_t palette,
                                           const game::battle::EffectPalettes& palettes);
  // A paletted image of the content (its asset id without the extension, e.g.
  // texture/etcdat/defeff) with a row of its CLUT, as a billboard texture.
  std::optional<std::size_t>
  sheetTexture(const std::string& image, std::int32_t palette,
               const game::battle::EffectPaletteRow* rewritten = nullptr);
  // One white texel, for the effects' flat-coloured lines.
  std::optional<std::size_t> plainTexture();
  // The flashes' glow: SPOT256's quarter at `u`, mirrored into the whole glow.
  std::optional<std::size_t> flashTexture(std::int32_t u);

private:
  FieldCore& core_;
  std::map<std::tuple<std::string, std::int32_t, std::optional<game::battle::EffectPaletteRow>>,
           std::optional<std::size_t>>
      effectTextures_;
  std::optional<std::optional<std::size_t>> plainTexture_;
  std::map<std::int32_t, std::optional<std::size_t>> flashTextures_;
};

} // namespace dwe::app
