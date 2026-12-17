#pragma once

#include <AssetId.hpp>
#include <CoreError.hpp>
#include <FileSystem.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// The results, ids, texts and mounted packs several tests of the assets module read the same way.
namespace dwe::assets::testing {

template <typename T>
std::string errorOf(const dwe::core::Result<T>& result) {
  return result ? std::string{} : result.error().message;
}

inline AssetId idOf(std::string_view text) {
  auto id = AssetId::parse(text);
  REQUIRE(id.has_value());
  return *id;
}

inline std::string textOf(const std::vector<std::byte>& bytes) {
  return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

inline std::vector<std::byte> toBytes(const std::vector<unsigned char>& values) {
  std::vector<std::byte> bytes(values.size());
  std::ranges::transform(values, bytes.begin(),
                         [](unsigned char value) { return std::byte{value}; });
  return bytes;
}

// The packs under these roots, mounted; the running case fails when they do not mount.
inline VirtualFileSystem mountedPacks(const MemoryFileSystem& memory,
                                      const std::vector<std::filesystem::path>& roots) {
  auto vfs = VirtualFileSystem::mount(memory, roots);
  REQUIRE_MESSAGE(vfs.has_value(), vfs.error().message);
  return std::move(*vfs);
}

} // namespace dwe::assets::testing
