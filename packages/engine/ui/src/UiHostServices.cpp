#include <FileSystem.hpp>
#include <ImageReference.hpp>
#include <UiGlyphArt.hpp>
#include <UiHostServices.hpp>

namespace dwe::ui {

namespace {

Result<DrawnImage> loadGlyph(std::string_view reference) {
  auto pixels = drawGlyph(reference.substr(GlyphPrefix.size()));
  if (!pixels) {
    return std::unexpected{pixels.error()};
  }
  const ImageSize size{.width = pixels->width, .height = pixels->height};
  return DrawnImage{.pixels = std::move(*pixels), .size = size};
}

} // namespace

Result<std::vector<std::byte>> PackFiles::read(std::string_view id) const {
  auto asset = AssetId::parse(id);
  if (!asset) {
    return std::unexpected{asset.error()};
  }
  return files_->read(*asset);
}

std::optional<FileSource> PackFiles::find(std::string_view id) const {
  auto asset = AssetId::parse(id);
  const assets::AssetSource* source = asset ? files_->resolve(*asset) : nullptr;
  if (source == nullptr) {
    return std::nullopt;
  }
  return FileSource{.pack = source->packId,
                    .file = assets::pathText(source->file),
                    .fileName = assets::pathText(source->file.filename()),
                    .extension = assets::pathText(source->file.extension())};
}

Result<void> PackFiles::checkEngineCode(std::uint32_t kind, std::string_view id) const {
  auto asset = AssetId::parse(id);
  if (!asset) {
    return std::unexpected{asset.error()};
  }
  return kind == HostCodeDocument ? rules_.documents(*files_, *asset)
                                  : rules_.scripts(*files_, *asset);
}

Result<DrawnImage> PackFiles::loadImage(std::string_view reference) const {
  if (reference.starts_with(GlyphPrefix)) {
    return loadGlyph(reference);
  }
  auto parsed = parseImageReference(reference);
  if (!parsed) {
    return std::unexpected{parsed.error()};
  }
  return loadDrawnImage(*files_, *parsed);
}

Result<ImageSize> PackFiles::imageSize(std::string_view reference) const {
  if (reference.starts_with(GlyphPrefix)) {
    return loadGlyph(reference).transform([](const DrawnImage& glyph) { return glyph.size; });
  }
  auto parsed = parseImageReference(reference);
  if (!parsed) {
    return std::unexpected{parsed.error()};
  }
  return ui::imageSize(*files_, *parsed);
}

double AppClock::seconds() const {
  if (clock_) {
    return clock_();
  }
  return std::chrono::duration<double>(std::chrono::steady_clock::now() - start_).count();
}

} // namespace dwe::ui
