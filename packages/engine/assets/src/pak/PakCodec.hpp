#pragma once

#include <CoreError.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

// The zstd side of a .pak archive: how writePak compresses an entry and how a reader expands one.
namespace dwe::assets::pak {

// Compresses a file into one zstd frame with fixed settings: the level, the content size in the
// frame header, and no checksum (the entry's SHA-1 covers it) or dictionary id. Returns nothing
// when that does not make it smaller.
core::Result<std::optional<std::vector<std::byte>>> compress(std::span<const std::byte> bytes);

// Expands one zstd frame that must hold exactly size bytes and nothing after it.
core::Result<std::vector<std::byte>> decompress(std::span<const std::byte> stored,
                                                std::uint64_t size);

} // namespace dwe::assets::pak
