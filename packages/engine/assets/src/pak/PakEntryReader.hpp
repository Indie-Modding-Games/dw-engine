#pragma once

#include <AssetsPak.hpp>
#include <CoreError.hpp>
#include <FileSystem.hpp>

#include <fstream>
#include <memory>
#include <string>

namespace dwe::assets::pak {

// An entry of an archive read as it is asked for: its stored bytes straight from the archive, or
// expanded by zstd piece by piece. Its SHA-1 is checked when its last byte is read; errors name
// the entry by path.
core::Result<std::unique_ptr<FileReader>> openEntryReader(std::string path, std::ifstream stream,
                                                          const PakEntry& entry);

} // namespace dwe::assets::pak
