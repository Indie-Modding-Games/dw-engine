#pragma once

#include <dwe/assets/image.hpp>
#include <dwe/assets/virtual_file_system.hpp>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::app {

// anim.c: animateEntityTexture: the fire and bird species flicker their flames by copying one of
// three strips of their texture over its top strip. Each strip is FlameStripRows rows of the first
// `width` texels; the three frames lie below the top one, frame n at rows 32 (n + 1).
inline constexpr std::uint32_t FlameStripRows = 32;

// The width in texels of the flame strip of each species that has one, from its folder's
// flame.yaml (`digimon/<id>/flame.yaml`: `width`). The original's widths are in VRAM words of its
// 4-bit images (0x1e, 0x28, 0x10, 0x2c), four texels each.
class FlameWidths {
public:
  static FlameWidths load(const assets::VirtualFileSystem& files);

  void add(std::string folder, std::uint32_t width);
  // The width for the species whose model is `model` (`digimon/<id>/model`); none for a species
  // without flames.
  [[nodiscard]] std::optional<std::uint32_t> of(std::string_view model) const;

private:
  std::map<std::string, std::uint32_t, std::less<>> widths_;
};

// The frame shown on the original's frame `frame` (PLAYTIME_FRAMES): on even frames, 2 when it is
// a multiple of 6, else 1 when a multiple of 4, else 0; none on odd frames, which keep the last.
[[nodiscard]] std::optional<std::uint32_t> flameStripFrame(std::uint64_t frame);

// The RGBA8 pixels of strip `strip` (0 to 2) of an image, `width` texels by FlameStripRows; empty
// when the image is too small for it.
[[nodiscard]] std::vector<std::byte> flameStripPixels(const assets::Image& image,
                                                      std::uint32_t width, std::uint32_t strip);

} // namespace dwe::app
