#pragma once

#include <string_view>

// The log and error messages of ui. Templates take their arguments in the order of their
// placeholders.
namespace dwe::ui::messages {

// What the host needs to start a UI (UiBackendHost.cpp).
inline constexpr std::string_view NoFileSystem = "the UI needs a file system";
inline constexpr std::string_view NoEngineCodeRules =
    "the UI needs the rules of which packs provide engine code";
inline constexpr std::string_view NoTexts = "cannot read the texts of the packs: {}";

// Bitmap font meta (font/main_meta.yaml).
inline constexpr std::string_view BitmapFontContext = "bitmap font";
inline constexpr std::string_view CellSizeTooSmall =
    "the cells must be at least one pixel wide and high";
inline constexpr std::string_view BaselineOutsideCell = "the baseline is outside the cells";
inline constexpr std::string_view AtlasPixelsMismatch =
    "the atlas has not as many pixels as its size says";
inline constexpr std::string_view GlyphOutsideAtlas = "the glyph's cell is outside the atlas";
inline constexpr std::string_view NotOneCharacter = "must be one character";

// ui/fonts/original_look.yaml.
inline constexpr std::string_view OriginalLookContext = "ui/fonts/original_look";
inline constexpr std::string_view UnknownTextFont =
    "the text font must be modern, original or classic";
inline constexpr std::string_view FallbackSizeNotPositive = "fallback_size must be above 0";
inline constexpr std::string_view FallbackPixelsNotPositive = "fallback_pixels must be above 0";
inline constexpr std::string_view FallbackScaleNotPositive =
    "a fallback face's scale must be above 0";
inline constexpr std::string_view FallbackChainWithoutFaces = "a fallback chain must name a face";
inline constexpr std::string_view FontFallbacksContext = "ui/fonts/fallbacks";
inline constexpr std::string_view FontAtlasOutsideFonts =
    "the game reads the font's exact pixels, so it must live under font/ (an id such as font/main)";

// Images named by documents and style sheets (image_reference.cpp): the asset id, then the
// problem's values.
inline constexpr std::string_view BadPaletteNumber = "'{}' is not a palette number";
inline constexpr std::string_view BadImageOption =
    "'{}' is not an image option: palette=<number> or tone=grey";
inline constexpr std::string_view BadMirroredColumns =
    "'{}' is not a count of mirrored columns: a whole number from 0 to {}";
inline constexpr std::string_view NoImage = "no image {} in the packs";
// A player's image of one (assets/image_replacement.hpp) that cannot be drawn: the game's is.
inline constexpr std::string_view ReplacementUnusable =
    "ui: the player's image {} of pack '{}' is not used, the game's {} is drawn: {}";
inline constexpr std::string_view ReplacementWrongSize =
    "ui: the player's image {} of pack '{}' is {}x{}, not {}x{} or a whole number of times larger "
    "with the same aspect ratio (up to {}x): the game's {} is drawn";
inline constexpr std::string_view ImageTooLarge =
    "the image {} is {}x{}, larger than {} on a side for the UI";
inline constexpr std::string_view UiImageOverBudget =
    "it takes {} bytes decoded over its {} levels, more than the {} the UI allows for one image";
inline constexpr std::string_view ImageFileTooLarge =
    "the file of the image {} has {} bytes, more than the UI reads ({})";
inline constexpr std::string_view ImageUnusable = "the image {} cannot be used: {}";
inline constexpr std::string_view NotAnImage = "{} is a {} file, not a PNG, a WebP or a KTX2 image";
inline constexpr std::string_view PaletteNeedsPng =
    "a palette of {} is asked for, but it is a {} file, not an indexed PNG";
inline constexpr std::string_view NoImageMeta =
    "a palette of {} is asked for, but it has no metadata with palettes";
inline constexpr std::string_view PaletteOutOfRange = "{} has no palette {}: it has {}";

// A UI addon's addon.yaml (ui_addon.cpp).
inline constexpr std::string_view UiAddonContext = "addon.yaml";
inline constexpr std::string_view UiAddonWhat = "a UI addon";
inline constexpr std::string_view UiAddonDocumentsWhat = "documents";
inline constexpr std::string_view BadUiAddonId =
    "must be 1 to 64 lowercase letters, digits and underscores";
inline constexpr std::string_view BadUiAddonText = "must be 1 to {} characters, on one line";
inline constexpr std::string_view BadUiAddonType = "must be ui or plugin";
inline constexpr std::string_view UiAddonScreensNotMapping =
    "must map each screen to its document (screens: <screen>: <document>)";
inline constexpr std::string_view UiAddonNeedsScreens = "a ui addon must name its screens";
inline constexpr std::string_view UiAddonNeedsDocuments = "a plugin must name its documents";
inline constexpr std::string_view UiAddonWrongPart = "a {} addon has no {}";
inline constexpr std::string_view UiAddonWantsOtherApi =
    "the addon {} works with the UI API {}, and the game has {}";
inline constexpr std::string_view BackendOtherAbi =
    "the backend {} is built for the ABI {}, and the game has {}";
inline constexpr std::string_view BackendWantsOtherApi =
    "the backend {} works with the UI API {}, and the game has {}";
inline constexpr std::string_view BackendOtherContract =
    "the backend {} is built for the contract {}, and the game has {}";
inline constexpr std::string_view UiAddonDocumentOutside =
    "must stay inside the addon's folder: no leading / and no ..";
inline constexpr std::string_view BadUiApiRange =
    "ui_api {} must be a version (0.8) or bounds (>=0.8 <0.12)";
inline constexpr std::string_view EmptyUiApiRange = "ui_api {} holds no version";
inline constexpr std::string_view UiAddonIdNotFolder =
    "the addon's id {} must be the name of its folder, {}";

} // namespace dwe::ui::messages
