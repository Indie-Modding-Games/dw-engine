#include <UiHostTypes.hpp>
#include <UiPlainName.hpp>
#include <UiSkin.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <span>
#include <utility>

#include "BackendMessages.hpp"

namespace dwe::ui {
namespace {

constexpr std::size_t SkinMaxNameLength = 64;
constexpr std::size_t RectangleValues = 4;
constexpr std::size_t SizeValues = 2;

// A name the style sheets use (a sprite sheet, a sprite): an RCSS identifier.
bool isStyleName(std::string_view name) {
  return !name.empty() && name.size() <= SkinMaxNameLength && name.front() >= 'a' &&
         name.front() <= 'z' && std::ranges::all_of(name, [](char c) {
           return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
         });
}

std::string styleName(YamlReader& reader, const YamlNode& node) {
  std::string name = reader.text(node);
  if (reader.ok() && !isStyleName(name)) {
    reader.fail(node, messages::BadStyleName);
  }
  return name;
}

std::optional<AssetId> assetId(YamlReader& reader, const YamlNode& node) {
  auto id = AssetId::parse(reader.text(node));
  if (!id) {
    reader.fail(node, id.error().message);
    return std::nullopt;
  }
  return std::move(*id);
}

std::vector<AssetId> assetIds(YamlReader& reader, const YamlNode& node, std::string_view what) {
  std::vector<AssetId> ids;
  for (const YamlNode& item : reader.sequence(node, what)) {
    if (auto id = assetId(reader, item)) {
      ids.push_back(std::move(*id));
    }
  }
  return ids;
}

SkinScreen readScreen(YamlReader& reader, const YamlNode& node) {
  SkinScreen screen;
  reader.expectKeys(node, messages::SkinScreenWhat, {}, {"styles", "document"});
  if (const YamlNode* styles = node.find("styles")) {
    screen.styles = assetIds(reader, *styles, messages::SkinStylesWhat);
  }
  if (const YamlNode* document = node.find("document")) {
    screen.document = assetId(reader, *document);
  }
  return screen;
}

SkinSprite readSprite(YamlReader& reader, const YamlEntry& entry) {
  const auto values = reader.sequence(entry.value, messages::SpriteRectangleWhat, RectangleValues);
  SkinSprite sprite{.name = entry.key, .x = 0, .y = 0, .width = 0, .height = 0};
  if (!isStyleName(entry.key)) {
    reader.fail(entry.value, messages::BadStyleName);
  }
  if (values.size() == RectangleValues) {
    sprite.x = reader.integer<std::uint32_t>(values[0]);
    sprite.y = reader.integer<std::uint32_t>(values[1]);
    sprite.width = reader.integer<std::uint32_t>(values[2]);
    sprite.height = reader.integer<std::uint32_t>(values[3]);
  }
  if (reader.ok() && (sprite.width == 0 || sprite.height == 0)) {
    reader.fail(entry.value, messages::EmptySprite);
  }
  return sprite;
}

void readOriginalSize(YamlReader& reader, const YamlNode& node, SkinSpriteSheet& sheet) {
  const auto values = reader.sequence(node, messages::OriginalSizeWhat, SizeValues);
  if (values.size() != SizeValues) {
    return;
  }
  sheet.originalWidth = reader.integer<std::uint32_t>(values[0]);
  sheet.originalHeight = reader.integer<std::uint32_t>(values[1]);
  if (reader.ok() && (*sheet.originalWidth == 0 || *sheet.originalHeight == 0)) {
    reader.fail(node, messages::EmptyOriginalSize);
  }
}

// The columns mirrored past the image's left and right edges (ImageReference::mirrorLeft).
void readMirrorSides(YamlReader& reader, const YamlNode& node, SkinSpriteSheet& sheet) {
  const auto values = reader.sequence(node, messages::MirrorSidesWhat, SizeValues);
  if (values.size() != SizeValues) {
    return;
  }
  const auto left = reader.integer<std::uint32_t>(values[0]);
  const auto right = reader.integer<std::uint32_t>(values[1]);
  if (reader.ok() && (left > MaxMirroredColumns || right > MaxMirroredColumns)) {
    reader.fail(node, formatMessage(messages::TooManyMirroredColumns, MaxMirroredColumns));
    return;
  }
  sheet.image.mirrorLeft = left;
  sheet.image.mirrorRight = right;
}

std::optional<SkinSpriteSheet> readSpriteSheet(YamlReader& reader, const YamlNode& node) {
  reader.expectKeys(
      node, messages::SpriteSheetWhat, {"name", "image", "sprites"},
      {"palette", "original_size", "dp_per_pixel", "upscale", "downscale", "mirror_sides"});
  std::string name = styleName(reader, reader.field(node, "name"));
  std::optional<AssetId> image = assetId(reader, reader.field(node, "image"));
  if (!image) {
    return std::nullopt;
  }
  SkinSpriteSheet sheet{.name = std::move(name),
                        .image = {.asset = std::move(*image), .palette = std::nullopt},
                        .originalWidth = std::nullopt,
                        .originalHeight = std::nullopt,
                        .dpPerPixel = DefaultDpPerPixel,
                        .sprites = {}};
  if (const YamlNode* palette = node.find("palette")) {
    sheet.image.palette = reader.integer<std::uint32_t>(*palette);
  }
  if (const YamlNode* upscale = node.find("upscale")) {
    const std::string mode = reader.text(*upscale);
    if (reader.ok() && mode != SmoothUpscaleName) {
      reader.fail(*upscale, formatMessage(messages::UnknownSheetUpscale, mode));
    }
    sheet.smooth = reader.ok();
  }
  if (const YamlNode* downscale = node.find("downscale")) {
    const std::string mode = reader.text(*downscale);
    if (reader.ok() && mode != SmoothDownscaleName) {
      reader.fail(*downscale, formatMessage(messages::UnknownSheetDownscale, mode));
    }
    sheet.image.mipmapped = reader.ok();
  }
  if (const YamlNode* sides = node.find("mirror_sides")) {
    readMirrorSides(reader, *sides, sheet);
  }
  if (const YamlNode* size = node.find("original_size")) {
    readOriginalSize(reader, *size, sheet);
  }
  if (const YamlNode* scale = node.find("dp_per_pixel")) {
    sheet.dpPerPixel = reader.number(*scale);
    if (reader.ok() && (!std::isfinite(sheet.dpPerPixel) || sheet.dpPerPixel < MinDpPerPixel ||
                        sheet.dpPerPixel > MaxDpPerPixel)) {
      reader.fail(*scale,
                  formatMessage(messages::DpPerPixelOutOfRange, MinDpPerPixel, MaxDpPerPixel));
    }
  }
  const YamlNode& sprites = reader.field(node, "sprites");
  if (reader.ok() && (!sprites.isMapping() || sprites.entries().empty())) {
    reader.fail(sprites, messages::NoSprites);
  }
  for (const YamlEntry& entry : reader.ok() ? sprites.entries() : std::span<const YamlEntry>{}) {
    sheet.sprites.push_back(readSprite(reader, entry));
  }
  return sheet;
}

// An element id of a document: what RML accepts in id="..." and the scripts look up.
bool isElementId(std::string_view id) {
  return !id.empty() && id.size() <= SkinMaxNameLength && std::ranges::all_of(id, [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' ||
           c == '-';
  });
}

SkinElementClasses readElementClasses(YamlReader& reader, const YamlNode& node) {
  SkinElementClasses classes;
  if (!node.isMapping()) {
    reader.fail(node, messages::DocumentClassesNotMapping);
    return classes;
  }
  for (const YamlEntry& entry : node.entries()) {
    if (!isElementId(entry.key)) {
      reader.fail(entry.value, messages::BadElementId);
    }
    std::vector<std::string>& names = classes[entry.key];
    const std::span<const YamlNode> items =
        reader.sequence(entry.value, messages::ElementClassesWhat);
    if (reader.ok() && items.empty()) {
      reader.fail(entry.value, messages::NoElementClasses);
    }
    for (const YamlNode& item : items) {
      std::string name = styleName(reader, item);
      if (!std::ranges::contains(names, name)) {
        names.push_back(std::move(name));
      }
    }
  }
  return classes;
}

void readDocumentClasses(YamlReader& reader, const YamlNode& node, Skin& skin) {
  if (!node.isMapping()) {
    reader.fail(node, messages::DocumentClassesNotMapping);
    return;
  }
  for (const YamlEntry& entry : node.entries()) {
    if (!isPlainName(entry.key)) {
      reader.fail(entry.value, messages::BadSkinName);
    }
    skin.documentClasses.insert_or_assign(entry.key, readElementClasses(reader, entry.value));
  }
}

SkinScreenLayout readScreenLayout(YamlReader& reader, const YamlNode& node) {
  SkinScreenLayout options;
  if (!node.isMapping()) {
    reader.fail(node, messages::LayoutNotMapping);
    return options;
  }
  for (const YamlEntry& entry : node.entries()) {
    if (!isPlainName(entry.key)) {
      reader.fail(entry.value, messages::BadSkinName);
    }
    options.insert_or_assign(entry.key, plainName(reader, entry.value, messages::BadSkinName));
  }
  return options;
}

void readLayout(YamlReader& reader, const YamlNode& node, Skin& skin) {
  if (!node.isMapping()) {
    reader.fail(node, messages::LayoutNotMapping);
    return;
  }
  for (const YamlEntry& entry : node.entries()) {
    if (!isPlainName(entry.key)) {
      reader.fail(entry.value, messages::BadSkinName);
    }
    skin.layout.insert_or_assign(entry.key, readScreenLayout(reader, entry.value));
  }
}

void readScreens(YamlReader& reader, const YamlNode& node, Skin& skin) {
  if (!node.isMapping()) {
    reader.fail(node, messages::ScreensNotMapping);
    return;
  }
  for (const YamlEntry& entry : node.entries()) {
    if (!isPlainName(entry.key)) {
      reader.fail(entry.value, messages::BadSkinName);
    }
    skin.screens.insert_or_assign(entry.key, readScreen(reader, entry.value));
  }
}

void readSpriteSheets(YamlReader& reader, const YamlNode& node, Skin& skin) {
  for (const YamlNode& sheet : reader.sequence(node, messages::SpriteSheetsWhat)) {
    if (auto read = readSpriteSheet(reader, sheet)) {
      skin.spriteSheets.push_back(std::move(*read));
    }
  }
}

void readCursorHotspot(YamlReader& reader, const YamlNode& node, Skin& skin) {
  const auto values = reader.sequence(node, messages::HotspotWhat, SizeValues);
  if (values.size() == SizeValues) {
    skin.cursorHotspotX = reader.integer<std::uint32_t>(values[0]);
    skin.cursorHotspotY = reader.integer<std::uint32_t>(values[1]);
  }
}

// Relative ids: `theme`, `screens.<pantalla>.styles` and `screens.<pantalla>.document` may be
// written without the skin's own folder prefix. They resolve to `ui/skins/<id>/…`. Ids that
// already start with `ui/skins/` are left as they are (the pre-relative form still parses).
// Sprite-sheet images and the `cursor` image name base assets too: cursor is the one exception,
// since a skin's own cursor lives next to it.
void resolveRelativeIds(Skin& skin) {
  if (skin.id.empty()) {
    return;
  }
  const std::string prefix = std::string{SkinsFolder} + skin.id + "/";
  const auto absolutize = [&](AssetId& id) {
    const std::string_view text = id.str();
    if (text.starts_with(SkinsFolder)) {
      return;
    }
    if (auto joined = AssetId::parse(prefix + std::string{text})) {
      id = std::move(*joined);
    }
  };
  for (AssetId& id : skin.theme) {
    absolutize(id);
  }
  for (auto& [screenName, screen] : skin.screens) {
    static_cast<void>(screenName);
    for (AssetId& id : screen.styles) {
      absolutize(id);
    }
    if (screen.document) {
      absolutize(*screen.document);
    }
  }
  if (skin.cursor) {
    absolutize(*skin.cursor);
  }
}

} // namespace

Result<Skin> parseSkin(std::string_view yaml) {
  auto tree = parseYaml(yaml);
  if (!tree) {
    return std::unexpected{tree.error()};
  }
  YamlReader reader;
  Skin skin;
  reader.expectKeys(*tree, messages::SkinWhat, {"id", "name"},
                    {"extends", "theme", "screens", "sprite_sheets", "document_classes", "layout",
                     "cursor", "cursor_hotspot", "hidden"});
  skin.id = plainName(reader, reader.field(*tree, "id"), messages::BadSkinName);
  skin.nameKey = reader.text(reader.field(*tree, "name"));
  if (const YamlNode* extends = tree->find("extends")) {
    skin.extends = plainName(reader, *extends, messages::BadSkinName);
  }
  if (const YamlNode* hidden = tree->find("hidden")) {
    skin.hidden = reader.boolean(*hidden);
  }
  if (const YamlNode* theme = tree->find("theme")) {
    skin.theme = assetIds(reader, *theme, messages::SkinThemeWhat);
  }
  if (const YamlNode* screens = tree->find("screens")) {
    readScreens(reader, *screens, skin);
  }
  if (const YamlNode* sheets = tree->find("sprite_sheets")) {
    readSpriteSheets(reader, *sheets, skin);
  }
  if (const YamlNode* classes = tree->find("document_classes")) {
    readDocumentClasses(reader, *classes, skin);
  }
  if (const YamlNode* layout = tree->find("layout")) {
    readLayout(reader, *layout, skin);
  }
  if (const YamlNode* cursor = tree->find("cursor")) {
    skin.cursor = assetId(reader, *cursor);
  }
  if (const YamlNode* hotspot = tree->find("cursor_hotspot")) {
    readCursorHotspot(reader, *hotspot, skin);
  }
  resolveRelativeIds(skin);
  return reader.finish(std::move(skin), messages::SkinContext);
}

Result<SkinChoice> parseSkinChoice(std::string_view yaml) {
  auto tree = parseYaml(yaml);
  if (!tree) {
    return std::unexpected{tree.error()};
  }
  YamlReader reader;
  reader.expectKeys(*tree, messages::SkinChoiceContext, {"default"}, {"fallback"});
  SkinChoice choice{.preferred =
                        plainName(reader, reader.field(*tree, "default"), messages::BadSkinName),
                    .fallback = std::nullopt};
  if (const YamlNode* fallback = tree->find("fallback")) {
    choice.fallback = plainName(reader, *fallback, messages::BadSkinName);
  }
  return reader.finish(std::move(choice), messages::SkinChoiceContext);
}

} // namespace dwe::ui
