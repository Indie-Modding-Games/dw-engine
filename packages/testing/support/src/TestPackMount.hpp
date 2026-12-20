#pragma once

#include <CoreError.hpp>
#include <FileSystem.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace dwe::test_support {

// The error of a result, or nothing: doctest -s prints the messages of passing assertions too.
template <typename T>
std::string errorMessage(const core::Result<T>& result) {
  return result ? std::string{} : result.error().message;
}

// The packs mounted as one file system; the running case fails when they do not mount.
inline std::unique_ptr<assets::VirtualFileSystem>
mountTestPacks(std::span<const assets::PackLocation> packs) {
  auto vfs = assets::VirtualFileSystem::mount(packs);
  REQUIRE_MESSAGE(vfs.has_value(), errorMessage(vfs));
  return std::make_unique<assets::VirtualFileSystem>(std::move(*vfs));
}

// One of the game's own packs, at root in fileSystem.
inline assets::PackLocation enginePack(const assets::FileSystem& fileSystem,
                                       std::filesystem::path root) {
  return {.fileSystem = &fileSystem,
          .root = std::move(root),
          .fillsGaps = false,
          .origin = assets::PackOrigin::Engine};
}

// Every file under `folder`, at any depth, copied into `memory` under `into`.
inline void copyFolderToMemory(assets::MemoryFileSystem& memory,
                               const std::filesystem::path& folder,
                               const std::filesystem::path& into) {
  for (const auto& entry : std::filesystem::recursive_directory_iterator{folder}) {
    if (entry.is_regular_file()) {
      std::ifstream stream{entry.path(), std::ios::binary};
      std::vector<char> text{std::istreambuf_iterator<char>{stream},
                             std::istreambuf_iterator<char>{}};
      REQUIRE_MESSAGE(!stream.bad(), entry.path().string());
      memory.addFile(into / entry.path().lexically_relative(folder),
                     std::as_bytes(std::span{text}));
    }
  }
}

} // namespace dwe::test_support
