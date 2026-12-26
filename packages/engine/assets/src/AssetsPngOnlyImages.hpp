#pragma once

#include <AssetId.hpp>
#include <CoreError.hpp>
#include <CoreYaml.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace dwe::assets {

// What the game reads of an image that it decodes from its PNG file instead of loading it as a
// texture.
enum class PngReading : std::uint8_t {
  // Its palette indices and its palette (decodeIndexedPng): the game chooses the palette while it
  // runs.
  Indexed,
  // Its exact pixels (decodePng): a lossy texture would change them.
  ExactPixels,
  // The same from a PNG or a WebP (decodePicture).
  Picture,
};

// A kind of image the game reads from its PNG, by a pattern of asset ids (matchesIdPattern).
struct PngOnlyImage {
  std::string_view pattern;
  PngReading reading;
};

// The ids of bitmap font atlases.
inline constexpr std::string_view FontAtlasPattern = "font/*";

// Every kind of image the game reads from its PNG. A cooked pack keeps them as PNG (dwx cook passes
// them through) and the content check refuses any other file for them, so a pack the game cannot
// read fails before the game runs. Both ask pngReadingOf, the one rule; a new kind is one more
// entry here.
inline constexpr std::array PngOnlyImages = {
    // loadMapImages: the backgrounds, whose palette the time of day picks, and the texture pages,
    // whose sprites each
    // pick a CLUT row; also those of a mod's maps (map/<pack>/<name>/..., ContentId::assetPath).
    PngOnlyImage{.pattern = "map/*/background_*", .reading = PngReading::Indexed},
    PngOnlyImage{.pattern = "map/*/*/background_*", .reading = PngReading::Indexed},
    PngOnlyImage{.pattern = "map/*/texture8/*", .reading = PngReading::Indexed},
    PngOnlyImage{.pattern = "map/*/texture4/*", .reading = PngReading::Indexed},
    PngOnlyImage{.pattern = "map/*/*/texture8/*", .reading = PngReading::Indexed},
    PngOnlyImage{.pattern = "map/*/*/texture4/*", .reading = PngReading::Indexed},
    // loadMapLayers: the pictures of a layered map, WebP or PNG.
    PngOnlyImage{.pattern = "map/*/layers/*", .reading = PngReading::Picture},
    PngOnlyImage{.pattern = "map/*/*/layers/*", .reading = PngReading::Picture},
    // The original look's title pictures (skin.yaml: ow-title, ow-boot and their wide sheets): the
    // skin asks for their only palette, smooths and mirrors them from the original's indices.
    PngOnlyImage{.pattern = "texture/etcna/title2", .reading = PngReading::Indexed},
    PngOnlyImage{.pattern = "texture/etcna/title256", .reading = PngReading::Indexed},
    // The clock panel of the original look (skin.yaml: ow-std-clock-panel), by its only palette.
    PngOnlyImage{.pattern = "texture/stddat/time", .reading = PngReading::Indexed},
    // readPalettedSheet and stpImage: a technique's sheet, whose palette its script picks and
    // rewrites, and the sheets battles and scenes share. Some have a single palette; the STP bit of
    // its colours is only in the metadata.
    PngOnlyImage{.pattern = "effect/*/texture", .reading = PngReading::Indexed},
    PngOnlyImage{.pattern = "texture/etcdat/spot256", .reading = PngReading::Indexed},
    PngOnlyImage{.pattern = "texture/etcdat/defeff", .reading = PngReading::Indexed},
    PngOnlyImage{.pattern = "texture/etcdat/feel_ef", .reading = PngReading::Indexed},
    PngOnlyImage{.pattern = "texture/etcdat/bi_in", .reading = PngReading::Indexed},
    PngOnlyImage{.pattern = "texture/etcdat/item", .reading = PngReading::Indexed},
    PngOnlyImage{.pattern = "texture/etcdat/etctim/002", .reading = PngReading::Indexed},
    PngOnlyImage{.pattern = "texture/etcdat/etctim/003", .reading = PngReading::Indexed},
    // ui::BitmapFont: the atlas of a bitmap font, whose alpha says which pixels are ink. The
    // original look's font
    // must name an atlas here (ui::parseOriginalLook and ui_text_font.schema.json refuse any
    // other).
    PngOnlyImage{.pattern = FontAtlasPattern, .reading = PngReading::ExactPixels},
};

// How the game reads the image of this id from its PNG, or nullopt when the game loads it as any
// texture: the rule that dwx cook, dwx validate and dwe-game --check-content share. `meta` is the
// image's `<id>_meta` document, or null when it has none: what the metadata declares may exempt an
// image that the id names (today nothing does), never add one. The metadata itself is never such an
// image.
std::optional<PngReading> pngReadingOf(const AssetId& id, const core::YamlNode* meta);

// Whether the metadata of an indexed image says that its palette is chosen while the game runs,
// because the same pixels are drawn with more than one CLUT row: it lists several palettes
// (creature textures, whose primitives each pick a row; multi-palette TIMs), or the image is a map
// TIM with a CLUT, whose sprites each pick a row (data.yaml: clut; -1 is row 480, which the time of
// day rewrites). dwx cook keeps those as PNG too, without an entry above.
bool paletteChosenAtRuntime(const core::YamlNode& meta);

// Opens the file of an image the game reads from its PNG as the game reads it. Fails when the file
// is not a PNG, or is not one the reading takes (an indexed one, for Indexed).
core::Result<void> openPngOnlyImage(PngReading reading, std::string_view extension,
                                    std::span<const std::byte> bytes);

} // namespace dwe::assets
