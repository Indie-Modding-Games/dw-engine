#pragma once

// Folders of the source tree (the team pack, the classic UI, a test mod) that the tests put in
// memory. The team pack and the UI are read from disk once per run; every copy after that shares
// the bytes read.

#include <FileSystem.hpp>
#include <TestPackMount.hpp>
#include <TestSupportUiPacks.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::ui::fixture {

// A whole file as text.
inline std::string readFile(const std::filesystem::path& path) {
  std::ifstream stream{path, std::ios::binary};
  return {std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}};
}

// Adds every regular file under `folder`, at any depth, to `memory`, under `into`.
inline void copyFolder(assets::MemoryFileSystem& memory, const std::filesystem::path& folder,
                       const std::filesystem::path& into) {
  test_support::copyFolderToMemory(memory, folder, into);
}

// Where the classic UI's pack goes in memory, next to packs/game.
inline constexpr std::string_view ClassicUiRoot = "packs/ui_classic";

// The team pack of the source tree under packs/game and the classic UI's pack under ClassicUiRoot,
// read from disk once per run. Copy them to change them.
inline const assets::MemoryFileSystem& teamPack() {
  static const std::unique_ptr<const assets::MemoryFileSystem> files = [] {
    auto memory = std::make_unique<assets::MemoryFileSystem>();
    copyFolder(*memory, test_support::gamePack(), "packs/game");
    copyFolder(*memory, test_support::classicUiPack(), ClassicUiRoot);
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
