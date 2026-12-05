#pragma once

#include <AssetId.hpp>
#include <CoreError.hpp>
#include <VirtualFileSystem.hpp>

#include <cstddef>
#include <expected>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::assets {

// The bytes of a file of the packs, by the text of its asset id.
inline core::Result<std::vector<std::byte>> readAssetById(const VirtualFileSystem& vfs,
                                                          std::string_view assetId) {
  auto id = AssetId::parse(assetId);
  if (!id) {
    return std::unexpected{id.error()};
  }
  return vfs.read(*id);
}

// The text of a YAML document of the packs, by the text of its asset id.
inline core::Result<std::string> readDocumentText(const VirtualFileSystem& vfs,
                                                  std::string_view assetId) {
  auto bytes = readAssetById(vfs, assetId);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  return std::string{reinterpret_cast<const char*>(bytes->data()), bytes->size()};
}

} // namespace dwe::assets
