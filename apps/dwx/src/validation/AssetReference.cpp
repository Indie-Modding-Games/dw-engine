#include "validation/AssetReference.hpp"

#include <ContentId.hpp>

#include <cstddef>
#include <format>
#include <utility>

#include "cook.hpp"
#include "validate.hpp"

namespace dwe::dwx::validation {

namespace {

constexpr std::string_view Placeholder = "{}";
constexpr std::string_view SiblingPrefix = "./";

// The asset a filled-in reference names: an id, or a file when its last segment has an extension.
core::Result<AssetReference> referenceOfTarget(const std::string& target) {
  const std::size_t leaf = target.rfind('/');
  const std::size_t dot = target.rfind('.');
  if (dot == std::string::npos || (leaf != std::string::npos && dot < leaf)) {
    auto id = assets::AssetId::parse(target);
    if (!id) {
      return std::unexpected{id.error()};
    }
    return AssetReference{.id = std::move(*id), .extension = {}};
  }
  auto id = assets::assetIdOfFile(target);
  if (!id) {
    return std::unexpected{id.error()};
  }
  return AssetReference{.id = std::move(*id), .extension = target.substr(dot + 1)};
}

} // namespace

core::Result<AssetReference> referenceOf(std::string_view annotation, std::string_view value,
                                         const assets::AssetId& document) {
  const std::size_t at = annotation.find(Placeholder);
  if (at == std::string_view::npos ||
      annotation.find(Placeholder, at + 1) != std::string_view::npos) {
    return core::fail(std::format("the schema's {} '{}' must have one {}", AssetReferenceKeyword,
                                  annotation, Placeholder));
  }
  // A namespaced content id names its folder per part: map/<pack>/<name>/data
  // (assets::ContentId::assetPath).
  std::string target = std::format("{}{}{}", annotation.substr(0, at),
                                   assets::contentAssetPath(value), annotation.substr(at + 2));
  if (target.starts_with(SiblingPrefix)) {
    target = folderOf(document) + target.substr(SiblingPrefix.size());
  }
  return referenceOfTarget(target);
}

bool isFileOfType(std::string_view extension, std::string_view named) {
  if (extension == named) {
    return true;
  }
  const Cooker* cooker = findCooker(cookers(), named);
  return cooker != nullptr && cooker->outputExtension == extension;
}

std::string extensionOf(const assets::AssetSource& source) {
  const std::string extension = source.file.extension().string();
  return extension.empty() ? extension : extension.substr(1);
}

std::string folderOf(const assets::AssetId& id) {
  const std::size_t slash = id.str().rfind('/');
  return slash == std::string::npos ? std::string{} : id.str().substr(0, slash + 1);
}

} // namespace dwe::dwx::validation
