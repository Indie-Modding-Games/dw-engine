#pragma once

// Folders of the source tree (the team pack, a test mod) that the tests put in memory. Each one is
// read from disk once per run; every copy after that shares the bytes read.

#include <dwe/assets/file_system.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <ios>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace dwe::ui::fixture {

inline std::vector<std::byte> readSourceFile(const std::filesystem::path& path) {
  std::ifstream stream{path, std::ios::binary | std::ios::ate};
  REQUIRE_MESSAGE(stream.good(), path.string());
  std::vector<std::byte> bytes(static_cast<std::size_t>(stream.tellg()));
  stream.seekg(0);
  stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  REQUIRE_MESSAGE(stream.gcount() == static_cast<std::streamsize>(bytes.size()), path.string());
  return bytes;
}

// Every regular file under `folder`, at any depth, in memory under `into`. Copy it to change it.
inline const assets::MemoryFileSystem& sourceFolder(const std::filesystem::path& folder,
                                                    const std::filesystem::path& into) {
  static std::map<std::pair<std::filesystem::path, std::filesystem::path>,
                  std::unique_ptr<assets::MemoryFileSystem>>
      read;
  auto& memory = read[{folder, into}];
  if (memory == nullptr) {
    memory = std::make_unique<assets::MemoryFileSystem>();
    for (const auto& entry : std::filesystem::recursive_directory_iterator{folder}) {
      if (entry.is_regular_file()) {
        memory->addFile(into / entry.path().lexically_relative(folder), readSourceFile(entry));
      }
    }
  }
  return *memory;
}

// Adds every file under `folder` to `memory`, under `into`.
inline void copyFolder(assets::MemoryFileSystem& memory, const std::filesystem::path& folder,
                       const std::filesystem::path& into) {
  const std::filesystem::path root = "source";
  const assets::MemoryFileSystem& source = sourceFolder(folder, root);
  auto files = source.listFiles(root);
  REQUIRE_MESSAGE(files.has_value(), folder.string());
  for (const std::string& file : *files) {
    auto bytes = source.readFile(root / file);
    REQUIRE(bytes.has_value());
    memory.addFile(into / file, std::move(*bytes));
  }
}

} // namespace dwe::ui::fixture
