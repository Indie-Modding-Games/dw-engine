#pragma once

// Folders of the source tree (the team pack, a test mod) that the tests put in memory. The team
// pack is read from disk once per run; every copy after that shares the bytes read.

#include <FileSystem.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace dwe::ui::fixture {

// A whole file as text.
inline std::string readFile(const std::filesystem::path& path) {
  std::ifstream stream{path, std::ios::binary};
  return {std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}};
}

inline std::vector<std::byte> readSourceFile(const std::filesystem::path& path) {
  std::ifstream stream{path, std::ios::binary | std::ios::ate};
  REQUIRE_MESSAGE(stream.good(), path.string());
  std::vector<std::byte> bytes(static_cast<std::size_t>(stream.tellg()));
  stream.seekg(0);
  stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  REQUIRE_MESSAGE(stream.gcount() == static_cast<std::streamsize>(bytes.size()), path.string());
  return bytes;
}

// Adds every regular file under `folder`, at any depth, to `memory`, under `into`.
inline void copyFolder(assets::MemoryFileSystem& memory, const std::filesystem::path& folder,
                       const std::filesystem::path& into) {
  for (const auto& entry : std::filesystem::recursive_directory_iterator{folder}) {
    if (entry.is_regular_file()) {
      memory.addFile(into / entry.path().lexically_relative(folder), readSourceFile(entry));
    }
  }
}

// The team pack of the source tree under packs/game, read from disk once per run. Copy it to change
// it.
inline const assets::MemoryFileSystem& teamPack() {
  static const std::unique_ptr<const assets::MemoryFileSystem> files = [] {
    auto memory = std::make_unique<assets::MemoryFileSystem>();
    copyFolder(*memory, DWE_GAME_PACK, "packs/game");
    return memory;
  }();
  return *files;
}

// Adds every file `source` holds under `from` to `memory`, under `into`.
inline void copyFiles(assets::MemoryFileSystem& memory, const assets::MemoryFileSystem& source,
                      const std::filesystem::path& from, const std::filesystem::path& into) {
  auto files = source.listFiles(from);
  REQUIRE_MESSAGE(files.has_value(), from.string());
  for (const std::string& file : *files) {
    auto bytes = source.readFile(from / file);
    REQUIRE(bytes.has_value());
    memory.addFile(into / file, std::move(*bytes));
  }
}

} // namespace dwe::ui::fixture
