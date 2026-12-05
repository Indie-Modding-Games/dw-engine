#pragma once

#include <AssetsPak.hpp>
#include <CoreError.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The bytes of a .pak archive (apps/docs/formats/pak.md): its header, table of contents and names,
// read and written.
namespace dwe::assets::pak {

// PNG-style: a byte above 0x7F and both line endings, so a transfer that mangles binary files
// breaks the magic.
inline constexpr std::array<std::byte, 8> Magic = {
    std::byte{0x89}, std::byte{'P'},  std::byte{'A'},  std::byte{'K'},
    std::byte{0x0D}, std::byte{0x0A}, std::byte{0x1A}, std::byte{0x0A}};
inline constexpr std::string_view ManifestName = "pack.yaml";

struct Header {
  std::uint32_t version = 0;
  std::uint32_t flags = 0;
  std::uint32_t entryCount = 0;
  std::uint32_t alignment = 0;
  std::uint64_t tocOffset = 0;
  std::uint64_t namesOffset = 0;
  std::uint64_t namesSize = 0;
  std::uint64_t manifestOffset = 0;
  std::uint64_t manifestSize = 0;
};

std::uint64_t alignUp(std::uint64_t value, std::uint64_t alignment);

std::string_view textOf(std::span<const std::byte> bytes);

Header parseHeader(std::span<const std::byte, PakHeaderSize> bytes);

// Checks the header against the file's size. The index (table of contents, names, manifest) runs
// without gaps from the table of contents to the end of the file, so the size bounds every
// allocation that follows.
std::optional<std::string> headerProblem(const Header& header, std::uint64_t fileSize);

// Reads the table of contents from the index (the bytes from the table of contents to the end of
// the file).
core::Result<std::vector<PakEntry>> parseEntries(const Header& header,
                                                 std::span<const std::byte> index);

std::vector<std::byte> headerBytes(const Header& header);

// The table of contents, the names and the manifest, in that order.
std::vector<std::byte> indexBytes(std::span<const PakEntry> entries,
                                  std::span<const std::byte> manifest);

} // namespace dwe::assets::pak
