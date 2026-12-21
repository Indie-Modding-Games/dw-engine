#include "fonts/UiFonts.hpp"

#include <BitmapFont.hpp>
#include <UiHostTypes.hpp>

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

Result<std::vector<FallbackChain>> loadFontFallbacks(const HostFiles& files) {
  auto id = AssetId::parse(FontFallbacksAsset);
  if (!id || !files.find(*id)) {
    return std::vector<FallbackChain>{};
  }
  auto bytes = files.read(*id);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  return parseFontFallbacks(fontTextOf(*bytes));
}

Result<BitmapFont> loadBitmapFont(const HostFiles& files, std::string_view atlasName,
                                  std::string_view metaName, int baseline) {
  auto atlasId = AssetId::parse(atlasName);
  auto metaId = AssetId::parse(metaName);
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
  auto atlas = decodePng(*png);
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
std::optional<BitmapFont> loadProportional(const HostFiles& files, const HostLog& log,
                                           const OriginalLook& look,
                                           const std::optional<BitmapFont>& original) {
  if (look.proportionalAtlas.empty() || !original) {
    return std::nullopt;
  }
  auto font = loadBitmapFont(files, look.proportionalAtlas, look.proportionalMeta,
                             look.proportionalBaseline);
  if (!font) {
    log.warning("{}", formatMessage(messages::BitmapFontUnavailable, look.proportionalAtlas,
                                    font.error().message));
    return std::nullopt;
  }
  font->addMissingFrom(*original);
  log.info("{}", formatMessage(messages::BitmapFontLoaded, look.proportionalAtlas,
                               font->characterCount(), font->cellWidth(), font->cellHeight()));
  return std::move(*font);
}

Result<OriginalLook> loadOriginalLook(const HostFiles& files, const AssetId& id) {
  auto bytes = files.read(id);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  return parseOriginalLook(fontTextOf(*bytes));
}

} // namespace

Result<void> UiFonts::loadFaces(const HostFiles& files) {
  int loaded = 0;
  for (const AssetId& id : files.ids("ui/fonts/")) {
    if (!id.str().starts_with("ui/fonts/")) {
      continue;
    }
    const std::optional<FileSource> source = files.find(id);
    const std::string extension = source->extension;
    if (extension != ".ttf" && extension != ".otf") {
      continue;
    }
    if (!Rml::LoadFontFace(id.str() + extension)) {
      return fail(std::format("could not load the font {}", id.str()));
    }
    ++loaded;
  }
  if (loaded == 0) {
    return fail("no fonts under ui/fonts/ in the packs");
  }
  return {};
}

Result<void> UiFonts::install(const HostFiles& files, RenderBridge& render) {
  auto id = AssetId::parse(OriginalLookAsset);
  if (!id || !files.find(*id)) {
    log_->warning("{}", formatMessage(messages::OriginalLookMissing, OriginalLookAsset));
    return {};
  }
  auto look = loadOriginalLook(files, *id);
  if (!look) {
    return std::unexpected{look.error()};
  }
  auto bitmap = loadBitmapFont(files, look->atlas, look->meta, look->baseline);
  if (bitmap) {
    log_->info("{}",
               formatMessage(messages::BitmapFontLoaded, look->atlas, bitmap->characterCount(),
                             bitmap->cellWidth(), bitmap->cellHeight()));
  } else {
    log_->warning(
        "{}", formatMessage(messages::BitmapFontUnavailable, look->atlas, bitmap.error().message));
  }
  std::optional<BitmapFont> original = bitmap ? std::optional{std::move(*bitmap)} : std::nullopt;
  std::optional<BitmapFont> proportional = loadProportional(files, *log_, *look, original);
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
  log_->info("{}", formatMessage(messages::TextFontChanged, textFontName(font)));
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
