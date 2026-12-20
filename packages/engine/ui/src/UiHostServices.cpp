#include <CoreLog.hpp>
#include <FileSystem.hpp>
#include <ImageReference.hpp>
#include <LocalizationTextCase.hpp>
#include <UiHostServices.hpp>

namespace dwe::ui {

Result<std::vector<std::byte>> PackFiles::read(const AssetId& id) const {
  return files_->read(id);
}

std::optional<FileSource> PackFiles::find(const AssetId& id) const {
  const assets::AssetSource* source = files_->resolve(id);
  if (source == nullptr) {
    return std::nullopt;
  }
  return FileSource{.pack = source->packId,
                    .file = assets::pathText(source->file),
                    .fileName = assets::pathText(source->file.filename()),
                    .extension = assets::pathText(source->file.extension())};
}

std::vector<AssetId> PackFiles::ids() const {
  return files_->ids();
}

Result<void> PackFiles::checkEngineScript(const AssetId& id) const {
  return rules_.scripts(*files_, id);
}

Result<void> PackFiles::checkEngineDocument(const AssetId& id) const {
  return rules_.documents(*files_, id);
}

Result<DrawnImage> PackFiles::loadImage(const ImageReference& reference) const {
  return loadDrawnImage(*files_, reference);
}

Result<ImageSize> PackFiles::imageSize(const ImageReference& reference) const {
  return ui::imageSize(*files_, reference);
}

void ProcessLog::write(LogLevel level, std::string_view message) const {
  switch (level) {
  case LogLevel::Debug:
    core::writeLog(core::LogLevel::Debug, message);
    break;
  case LogLevel::Info:
    core::writeLog(core::LogLevel::Info, message);
    break;
  case LogLevel::Warning:
    core::writeLog(core::LogLevel::Warning, message);
    break;
  case LogLevel::Error:
    core::writeLog(core::LogLevel::Error, message);
    break;
  }
}

double AppClock::seconds() const {
  if (clock_) {
    return clock_();
  }
  return std::chrono::duration<double>(std::chrono::steady_clock::now() - start_).count();
}

std::string CatalogText::text(std::string_view key, std::span<const TextArgument> arguments) const {
  std::vector<localization::TextArgument> filled;
  filled.reserve(arguments.size());
  for (const TextArgument& argument : arguments) {
    filled.push_back({.name = argument.name, .value = argument.value});
  }
  return texts_->text(key, filled);
}

std::string_view CatalogText::language() const {
  return texts_->language();
}

std::vector<std::string> CatalogText::languages() const {
  return {texts_->languages().begin(), texts_->languages().end()};
}

std::string CatalogText::languageInUse() const {
  const localization::Catalog* catalog = localization::catalogInUse();
  return catalog != nullptr ? catalog->language() : std::string{};
}

std::string CatalogText::upperCase(std::string_view text, std::string_view language) const {
  return localization::upperCase(text, language);
}

std::string CatalogText::lowerCase(std::string_view text, std::string_view language) const {
  return localization::lowerCase(text, language);
}

std::string CatalogText::numberText(double value) const {
  return localization::numberText(value);
}

} // namespace dwe::ui
