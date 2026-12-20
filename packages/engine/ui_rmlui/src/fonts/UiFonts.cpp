#include "fonts/UiFonts.hpp"

#include <AssetsImage.hpp>
#include <BitmapFont.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>

#include <RmlUi/Core/Core.h>

#include <cstddef>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "BackendMessages.hpp"

namespace dwe::ui {
namespace {

std::string_view fontTextOf(std::span<const std::byte> bytes) {
  return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

core::Result<std::vector<FallbackChain>> loadFontFallbacks(const assets::VirtualFileSystem& files) {
  auto id = assets::AssetId::parse(FontFallbacksAsset);
  if (!id || files.resolve(*id) == nullptr) {
    return std::vector<FallbackChain>{};
  }
  auto bytes = files.read(*id);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  return parseFontFallbacks(fontTextOf(*bytes));
}

core::Result<BitmapFont> loadBitmapFont(const assets::VirtualFileSystem& files,
                                        std::string_view atlasName, std::string_view metaName,
                                        int baseline) {
  auto atlasId = assets::AssetId::parse(atlasName);
  auto metaId = assets::AssetId::parse(metaName);
  if (!atlasId) {
    return std::unexpected{atlasId.error()};
  }
  if (!metaId) {
    return std::unexpected{metaId.error()};
  }
  auto png = files.read(*atlasId);
  if (!png) {
    return std::unexpected{png.error()};
  }
  auto atlas = assets::decodePng(*png);
  if (!atlas) {
    return std::unexpected{atlas.error()};
  }
  auto meta = files.read(*metaId);
  if (!meta) {
    return std::unexpected{meta.error()};
  }
  return BitmapFont::parse(fontTextOf(*meta), std::move(*atlas), baseline);
}

// The proportional font with the original's glyphs for the characters it lacks, or nothing when the
// packs name none or the original's font is missing (it needs those glyphs).
std::optional<BitmapFont> loadProportional(const assets::VirtualFileSystem& files,
                                           const OriginalLook& look,
                                           const std::optional<BitmapFont>& original) {
  if (look.proportionalAtlas.empty() || !original) {
    return std::nullopt;
  }
  auto font = loadBitmapFont(files, look.proportionalAtlas, look.proportionalMeta,
                             look.proportionalBaseline);
  if (!font) {
    core::logWarning("{}", core::formatMessage(messages::BitmapFontUnavailable,
                                               look.proportionalAtlas, font.error().message));
    return std::nullopt;
  }
  font->addMissingFrom(*original);
  core::logInfo("{}",
                core::formatMessage(messages::BitmapFontLoaded, look.proportionalAtlas,
                                    font->characterCount(), font->cellWidth(), font->cellHeight()));
  return std::move(*font);
}

core::Result<OriginalLook> loadOriginalLook(const assets::VirtualFileSystem& files,
                                            const assets::AssetId& id) {
  auto bytes = files.read(id);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  return parseOriginalLook(fontTextOf(*bytes));
}

} // namespace

core::Result<void> UiFonts::loadFaces(const assets::VirtualFileSystem& files) {
  int loaded = 0;
  for (const assets::AssetId& id : files.ids()) {
    if (!id.str().starts_with("ui/fonts/")) {
      continue;
    }
    const assets::AssetSource* source = files.resolve(id);
    const std::string extension = source->file.extension().string();
    if (extension != ".ttf" && extension != ".otf") {
      continue;
    }
    if (!Rml::LoadFontFace(id.str() + extension)) {
      return core::fail(std::format("could not load the font {}", id.str()));
    }
    ++loaded;
  }
  if (loaded == 0) {
    return core::fail("no fonts under ui/fonts/ in the packs");
  }
  return {};
}

core::Result<void> UiFonts::install(const assets::VirtualFileSystem& files, RenderBridge& render) {
  auto id = assets::AssetId::parse(OriginalLookAsset);
  if (!id || files.resolve(*id) == nullptr) {
    core::logWarning("{}", core::formatMessage(messages::OriginalLookMissing, OriginalLookAsset));
    return {};
  }
  auto look = loadOriginalLook(files, *id);
  if (!look) {
    return std::unexpected{look.error()};
  }
  auto bitmap = loadBitmapFont(files, look->atlas, look->meta, look->baseline);
  if (bitmap) {
    core::logInfo("{}", core::formatMessage(messages::BitmapFontLoaded, look->atlas,
                                            bitmap->characterCount(), bitmap->cellWidth(),
                                            bitmap->cellHeight()));
  } else {
    core::logWarning("{}", core::formatMessage(messages::BitmapFontUnavailable, look->atlas,
                                               bitmap.error().message));
  }
  std::optional<BitmapFont> original = bitmap ? std::optional{std::move(*bitmap)} : std::nullopt;
  std::optional<BitmapFont> proportional = loadProportional(files, *look, original);
  engine_ = std::make_unique<FontEngine>(*Rml::GetFontEngineInterface(), std::move(*look),
                                         std::move(original), std::move(proportional));
  auto chains = loadFontFallbacks(files);
  if (!chains) {
    return std::unexpected{chains.error()};
  }
  engine_->chains().set(std::move(*chains));
  engine_->originalLook().bitmaps().setBeforeAtlas([&render] { render.generateNextSharp(); });
  Rml::SetFontEngineInterface(engine_.get());
  return {};
}

void UiFonts::setTextFont(TextFont font) {
  if (engine_ == nullptr || engine_->originalLook().textFont() == font) {
    return;
  }
  engine_->originalLook().setTextFont(font);
  core::logInfo("{}", core::formatMessage(messages::TextFontChanged, textFontName(font)));
  // RmlUi asks for the faces again, so every element with the family lays out and draws with the
  // new font.
  Rml::ReleaseFontResources();
}

TextFont UiFonts::textFont() const {
  return engine_ != nullptr ? engine_->originalLook().textFont() : TextFont::Modern;
}

bool UiFonts::covers(std::string_view text) const {
  return engine_ == nullptr || engine_->coverages().covers(text);
}

void UiFonts::setDpRatio(float ratio) {
  if (engine_ != nullptr) {
    engine_->originalLook().bitmaps().setDpRatio(ratio);
  }
}

bool UiFonts::setLanguage(std::string_view language) {
  return engine_ != nullptr && engine_->chains().setLanguage(language);
}

} // namespace dwe::ui
