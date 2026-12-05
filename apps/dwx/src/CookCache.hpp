#pragma once

#include <CoreError.hpp>

#include <cstddef>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>

// What a cook leaves next to its output so the next cook can keep what did not change: the source
// and cooker of each output file, in a hidden file that also marks the folder as dwx cook's.
namespace dwe::dwx::cooking {

inline constexpr std::string_view ManifestName = "pack.yaml";
// Hidden, so the virtual file system does not take it for an asset. It marks the folder as written
// by dwx cook.
inline constexpr std::string_view CacheFile = ".dwx-cook";

// What the cache knows about one output file: the source and cooker it came from and its own
// digest.
struct CacheRecord {
  std::string source;
  std::string cooker;
  std::string sha1;
};

// By output path inside the pack.
using Cache = std::map<std::string, CacheRecord, std::less<>>;

inline std::string_view textOf(std::span<const std::byte> bytes) {
  return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

// Reads the cache of an earlier cook. One that does not parse counts as empty: everything cooks
// again.
Cache readCache(const std::filesystem::path& file);
core::Result<void> writeCache(const std::filesystem::path& file, const Cache& cache);
// Returns the digest of an output file if an earlier cook wrote it from the same source with the
// same cooker and it has not changed since.
std::optional<std::string> keptDigest(const Cache& cache, const std::string& outputPath,
                                      const CacheRecord& record,
                                      const std::filesystem::path& output);
// Makes the output folder ready and returns the cache of the cook that wrote it, if any.
core::Result<Cache> prepareOutputFolder(const std::filesystem::path& pack,
                                        const std::filesystem::path& out);
// Removes the files of an earlier cook that no asset makes any more, and the folders that leaves
// empty.
core::Result<std::size_t> removeStaleFiles(const std::filesystem::path& out, const Cache& written);

} // namespace dwe::dwx::cooking
