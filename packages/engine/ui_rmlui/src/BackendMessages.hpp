#pragma once

#include <string_view>

// The log and error messages of ui_rmlui. Templates take their arguments in the order of their
// placeholders.
namespace dwe::ui::messages {

// Lua that documents bring (code_trust.cpp, scripting.cpp).
inline constexpr std::string_view AddonTemplateInEngineDocument =
    "{} is an addon's template, read by a document of the engine: its code does not run";
inline constexpr std::string_view CodeOutsideLoad =
    "an event attribute or inline script outside a document's load does not run: only a document of the base and "
    "remaster layers runs its own code";
// A C string: Lua takes it without a size.
inline constexpr const char* EventAttributeFromScript =
    "set_attribute cannot set an event attribute (on...): its value would run as Lua";

inline constexpr std::string_view NoTexts = "cannot read the texts of the packs: {}";

// Loading the "original look" font: the asset id and the problem.
inline constexpr std::string_view OriginalLookMissing =
    "ui: no {} in the packs; there is no original look font";
inline constexpr std::string_view BitmapFontUnavailable =
    "ui: the original bitmap font ({}) cannot be read: {}; original look text uses the modern font";
inline constexpr std::string_view BitmapFontLoaded =
    "ui: original bitmap font {}: {} characters, {}x{} cells";
inline constexpr std::string_view TextFontChanged = "ui: original look text font: {}";

// Turning a UI addon or a plugin on (addons/UiAddons.cpp).
inline constexpr std::string_view UiAddonWantsOtherApi =
    "the addon {} works with the UI API {}, and the game has {}";
inline constexpr std::string_view UiAddonNotUi = "{} is a plugin, not a whole UI";
inline constexpr std::string_view UiAddonNotPlugin = "{} is a whole UI, not a plugin";
inline constexpr std::string_view UiAddonFailed = "the UI addon {} cannot load: {}";
inline constexpr std::string_view UiAddonOn = "ui: the UI addon {} is on";
inline constexpr std::string_view UiPluginOn = "ui: the plugin {} is on";
inline constexpr std::string_view UiPluginAlreadyOn = "the plugin {} is already on";
inline constexpr std::string_view UiAddonUnknownScreen =
    "the addon {} shows the screen {}, which the game does not have";

// skin.yaml and ui/ui_skin.yaml (skin.cpp).
inline constexpr std::string_view SkinContext = "skin";
inline constexpr std::string_view SkinChoiceContext = "ui/ui_skin";
inline constexpr std::string_view SkinWhat = "a skin";
inline constexpr std::string_view SkinThemeWhat = "theme";
inline constexpr std::string_view SkinScreenWhat = "a screen";
inline constexpr std::string_view SkinStylesWhat = "styles";
inline constexpr std::string_view SpriteSheetsWhat = "sprite_sheets";
inline constexpr std::string_view SpriteSheetWhat = "a sprite sheet";
inline constexpr std::string_view SpriteRectangleWhat = "a sprite: [x, y, width, height]";
inline constexpr std::string_view OriginalSizeWhat = "original_size: [width, height]";
inline constexpr std::string_view HotspotWhat = "cursor_hotspot: [x, y]";
inline constexpr std::string_view MirrorSidesWhat = "mirror_sides: [left, right]";
inline constexpr std::string_view TooManyMirroredColumns =
    "mirror_sides counts at most {} columns a side";
inline constexpr std::string_view DocumentClassesNotMapping =
    "must map each name to its entries (document_classes: <document>: <element id>: [classes])";
inline constexpr std::string_view BadElementId =
    "must be 1 to 64 letters, digits, underscores and hyphens";
inline constexpr std::string_view ElementClassesWhat = "the classes of an element";
inline constexpr std::string_view NoElementClasses = "must name at least one class";
inline constexpr std::string_view SkinClassesUnknownElement =
    "ui: the skin {} puts classes on #{} of the document {}, which has no such element";
inline constexpr std::string_view SkinClassesUnknownDocument =
    "ui: the skin {} puts classes on elements of the document {}, which the game does not load";
inline constexpr std::string_view BadSkinName =
    "must be 1 to 64 lowercase letters, digits and underscores";
inline constexpr std::string_view BadStyleName =
    "must be 1 to 64 lowercase letters, digits, underscores and hyphens, starting with a letter";
inline constexpr std::string_view LayoutNotMapping =
    "must map each name to its options (layout: <document>: <option>: <value>)";
inline constexpr std::string_view ScreensNotMapping =
    "screens must map screen names to their styles";
inline constexpr std::string_view EmptySprite = "a sprite must be at least one pixel wide and high";
inline constexpr std::string_view EmptyOriginalSize =
    "the original size must be at least one pixel wide and high";
inline constexpr std::string_view DpPerPixelOutOfRange =
    "dp_per_pixel must be a number from {} to {}";
inline constexpr std::string_view NoSprites = "sprites must map sprite names to rectangles";
inline constexpr std::string_view UnknownSheetUpscale = "upscale must be smooth, not '{}'";

// The skins of the packs (skin_catalog.cpp): the skin's folder or id, then the problem.
inline constexpr std::string_view SkinLeftOut = "ui: the skin {} is left out: {}";
inline constexpr std::string_view SkinIdNotFolder = "its id is {}, not {}, the name of its folder";
inline constexpr std::string_view SkinAssetMissing = "the packs have no {} of the type it needs";
inline constexpr std::string_view SkinBaseMissing = "it extends '{}', which is not offered";
inline constexpr std::string_view SkinExtendsLoop =
    "it extends '{}', which comes back to it through extends";
inline constexpr std::string_view NoSkinChoice =
    "ui: no {} in the packs; the UI starts without a skin";
inline constexpr std::string_view BadSkinChoice =
    "ui: {} cannot be read: {}; the UI starts without a skin";
inline constexpr std::string_view DefaultSkinFallback =
    "ui: the packs start with the skin {}, which is not offered; the UI starts with its fallback, {}";
inline constexpr std::string_view DefaultSkinNotOffered =
    "ui: the packs start with the skin {}, which is not offered";

// Sprite sheets of a skin (sprite_sheet_rcss.cpp, skin_styler.cpp).
inline constexpr std::string_view SpriteSheetSizeMismatch =
    "the sprite sheet {} is {}x{} pixels: not its original size times a whole number";
inline constexpr std::string_view SpriteOutsideImage =
    "the sprite {} is outside the image of the sprite sheet {}";
inline constexpr std::string_view SpriteSheetUnusable =
    "ui: the sprite sheet {} of the skin {} is left out: {}";
inline constexpr std::string_view DuplicateSprite =
    "ui: the skin {} names the sprite {} in the sprite sheets {} and {}; the one in {} is used";
inline constexpr std::string_view SkinStyleUnreadable =
    "ui: the style sheet {} of the skin {} cannot be read";

// Switching skins (ui.cpp).
inline constexpr std::string_view UnknownSkin = "no skin '{}' in the packs";
inline constexpr std::string_view SkinChanged = "ui: skin {}";
inline constexpr std::string_view SkinsReloaded = "ui: skins read again ({} offered)";
inline constexpr std::string_view SkinReloadLostSkin =
    "ui: the edited skins no longer offer '{}', the skin in use; the old ones stay until the next edit";
inline constexpr std::string_view SkinSwitchFailed =
    "the skin '{}' cannot be used: {}; the UI keeps '{}'";
inline constexpr std::string_view DocumentReloadFailed = "could not reload {}: {}";
inline constexpr std::string_view DocumentReloaded = "ui: reloaded {}";

} // namespace dwe::ui::messages
