#include <AssetId.hpp>
#include <ContentId.hpp>
#include <CoreLog.hpp>
#include <MapSigns.hpp>
#include <PackManifest.hpp>
#include <VirtualFileSystem.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <optional>
#include <utility>

namespace dwe::signs {
namespace {

constexpr std::string_view FontFolder = "ui/fonts/";
constexpr std::array<std::pair<std::string_view, std::string_view>, 4> CjkFallbacks{{
    {"zh_hant", "cjk/noto_sans_cjk_tc"},
    {"zh", "cjk/noto_sans_cjk_sc"},
    {"ja", "cjk/noto_sans_cjk_jp"},
    {"ko", "cjk/noto_sans_cjk_kr"},
}};

// The game's overlay of this name, or the one a style of the art brings.
std::optional<SignOverlay> readOverlay(const assets::VirtualFileSystem& files,
                                       const std::string& id, std::string_view style = {}) {
  const auto assetId = assets::AssetId::parse(id);
  const assets::AssetSource* source = nullptr;
  if (assetId) {
    source = style.empty() ? files.resolve(*assetId) : files.styled(*assetId, style);
  }
  if (source == nullptr) {
    return std::nullopt;
  }
  const auto bytes = files.read(*source);
  if (!bytes) {
    core::logWarning("signs: {}: {}", id, bytes.error().message);
    return std::nullopt;
  }
  auto overlay = parseSignOverlay(
      std::string_view{reinterpret_cast<const char*>(bytes->data()), bytes->size()});
  if (!overlay) {
    core::logWarning("signs: {}: {}", id, overlay.error().message);
    return std::nullopt;
  }
  return std::move(*overlay);
}

} // namespace

std::string signOverlayId(std::string_view mapId) {
  return std::format("signs/{}", assets::contentAssetPath(mapId));
}

std::string signOverlayId(std::string_view mapId, std::string_view language) {
  return std::format("signs/{}/{}", language, assets::contentAssetPath(mapId));
}

MapSigns::MapSigns(const assets::VirtualFileSystem& files) : files_(&files) {}

SignOverlay MapSigns::overlay(std::string_view mapId, std::string_view language) const {
  SignOverlay common = readOverlay(*files_, signOverlayId(mapId)).value_or(SignOverlay{});
  if (const auto own = readOverlay(*files_, signOverlayId(mapId, language))) {
    return mergeSignOverlays(std::move(common), *own);
  }
  return common;
}

SignOverlay MapSigns::words(std::string_view mapId) const {
  return readOverlay(*files_, signOverlayId(mapId), assets::MapArtStyle).value_or(SignOverlay{});
}

SignResources MapSigns::resources(std::string_view language, TextOf text) {
  return {.text = std::move(text),
          .font = [this, language = std::string{language}](std::string_view name) {
            return font(name, language);
          }};
}

const PaintedSigns& MapSigns::painted(const assets::MapImages& original,
                                      const assets::MapObjects* objects, std::string_view mapId,
                                      std::string_view language, std::uint32_t textRevision,
                                      const TextOf& text) {
  const std::string key = std::format("{}|{}|{}", mapId, language, textRevision);
  if (const auto found = painted_.find(key); found != painted_.end()) {
    return found->second;
  }
  const SignOverlay signs = overlay(mapId, language);
  PaintedSigns painted;
  if (!signs.signs.empty()) {
    painted = paintSigns(original, signs.signs, resources(language, text), objects);
    for (const std::string& warning : painted.warnings) {
      core::logWarning("signs: map {}: {}", mapId, warning);
    }
  }
  return painted_.emplace(key, std::move(painted)).first->second;
}

std::vector<SignTextLayout> MapSigns::layouts(std::string_view mapId, std::string_view language,
                                              const TextOf& text) {
  const SignOverlay signs = overlay(mapId, language);
  return layOutSigns(signs.signs, resources(language, text));
}

std::optional<SignFont> MapSigns::loadFont(std::string_view name) const {
  const auto id = assets::AssetId::parse(std::format("{}{}", FontFolder, name));
  if (!id || files_->resolve(*id) == nullptr) {
    return std::nullopt;
  }
  auto bytes = files_->read(*id);
  if (!bytes) {
    core::logWarning("signs: font {}: {}", name, bytes.error().message);
    return std::nullopt;
  }
  auto font = SignFont::load(std::move(*bytes));
  if (!font) {
    core::logWarning("signs: font {}: {}", name, font.error().message);
    return std::nullopt;
  }
  return std::move(*font);
}

const SignFont* MapSigns::font(std::string_view name, std::string_view language) {
  const std::string key = std::format("{}|{}", name, language);
  if (const auto found = fonts_.find(key); found != fonts_.end()) {
    return found->second.get();
  }
  std::unique_ptr<SignFont> loaded;
  if (auto font = loadFont(name)) {
    loaded = std::make_unique<SignFont>(std::move(*font));
    auto order = CjkFallbacks;
    std::ranges::stable_partition(
        order, [&](const auto& face) { return language.starts_with(face.first); });
    for (const auto& [faceLanguage, file] : order) {
      if (auto fallback = loadFont(file)) {
        loaded->addFallback(std::move(*fallback));
      }
    }
  }
  return fonts_.emplace(key, std::move(loaded)).first->second.get();
}

} // namespace dwe::signs
