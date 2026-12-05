#include "CookCache.hpp"

#include <CoreYaml.hpp>
#include <FileSystem.hpp>

#include <algorithm>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "cook.hpp"
#include "dwx.hpp"

namespace dwe::dwx::cooking {

namespace {

using core::YamlNode;

} // namespace

// Reads the cache of an earlier cook. One that does not parse counts as empty: everything cooks
// again.
Cache readCache(const std::filesystem::path& file) {
  Cache cache;
  const auto bytes = assets::DiskFileSystem{}.readFile(file);
  if (!bytes) {
    return cache;
  }
  const auto root = core::parseYaml(textOf(*bytes));
  const YamlNode* outputs = root && root->isMapping() ? root->find("outputs") : nullptr;
  if (outputs == nullptr || !outputs->isSequence()) {
    return cache;
  }
  const auto field = [](const YamlNode& item, std::string_view key) -> std::optional<std::string> {
    const YamlNode* value = item.find(key);
    return value != nullptr && value->isScalar() ? std::optional{value->text()} : std::nullopt;
  };
  for (const YamlNode& item : outputs->items()) {
    if (!item.isMapping()) {
      continue;
    }
    auto path = field(item, "path");
    auto source = field(item, "source");
    auto cooker = field(item, "cooker");
    auto sha1 = field(item, "sha1");
    if (path && source && cooker && sha1) {
      cache.insert_or_assign(std::move(*path), CacheRecord{.source = std::move(*source),
                                                           .cooker = std::move(*cooker),
                                                           .sha1 = std::move(*sha1)});
    }
  }
  return cache;
}

core::Result<void> writeCache(const std::filesystem::path& file, const Cache& cache) {
  const auto quoted = [](const std::string& text) {
    return YamlNode::scalar(text, YamlNode::ScalarStyle::Quoted);
  };
  YamlNode outputs = YamlNode::sequence();
  for (const auto& [path, record] : cache) {
    YamlNode item = YamlNode::mapping();
    item.set("path", quoted(path));
    item.set("source", quoted(record.source));
    item.set("cooker", quoted(record.cooker));
    item.set("sha1", quoted(record.sha1));
    outputs.append(std::move(item));
  }
  YamlNode root = YamlNode::mapping();
  root.set("outputs", std::move(outputs));
  const auto text = core::emitYaml(root);
  if (!text) {
    return std::unexpected{text.error()};
  }
  return writeFile(file, std::as_bytes(std::span{*text}));
}

// Returns the digest of an output file if an earlier cook wrote it from the same source with the
// same cooker and it has not changed since.
std::optional<std::string> keptDigest(const Cache& cache, const std::string& outputPath,
                                      const CacheRecord& record,
                                      const std::filesystem::path& output) {
  const auto earlier = cache.find(outputPath);
  if (earlier == cache.end() || earlier->second.source != record.source ||
      earlier->second.cooker != record.cooker) {
    return std::nullopt;
  }
  const auto digest = hashFile(output);
  if (!digest || core::toHex(*digest) != earlier->second.sha1) {
    return std::nullopt;
  }
  return earlier->second.sha1;
}

// Makes the output folder ready and returns the cache of the cook that wrote it, if any.
core::Result<Cache> prepareOutputFolder(const std::filesystem::path& pack,
                                        const std::filesystem::path& out) {
  std::error_code error;
  const std::filesystem::path packPath = std::filesystem::weakly_canonical(pack, error);
  const std::filesystem::path outPath = std::filesystem::weakly_canonical(out, error);
  if (error) {
    return core::fail(std::format("cannot resolve {}: {}", out.string(), error.message()));
  }
  if (isWithin(outPath, packPath) || isWithin(packPath, outPath)) {
    return core::fail(std::format("the output folder {} and the pack {} must not hold each other",
                                  out.string(), pack.string()));
  }
  if (std::filesystem::exists(out, error) && !std::filesystem::is_directory(out, error)) {
    return core::fail(std::format("{} is not a folder", out.string()));
  }
  if (std::filesystem::exists(out / CacheFile, error)) {
    return readCache(out / CacheFile);
  }
  if (std::filesystem::exists(out, error) && !std::filesystem::is_empty(out, error)) {
    return core::fail(std::format(
        "{} is not empty and dwx cook did not write it; choose another folder", out.string()));
  }
  // Marked at once, so a cook that stops halfway leaves a folder the next cook takes over.
  if (auto marked = writeCache(out / CacheFile, {}); !marked) {
    return std::unexpected{marked.error()};
  }
  return Cache{};
}

// Removes the files of an earlier cook that no asset makes any more, and the folders that leaves
// empty.
core::Result<std::size_t> removeStaleFiles(const std::filesystem::path& out, const Cache& written) {
  const auto files = assets::DiskFileSystem{}.listFiles(out);
  if (!files) {
    return std::unexpected{files.error()};
  }
  std::size_t removed = 0;
  std::error_code error;
  for (const std::string& file : *files) {
    if (file == ManifestName || written.contains(file)) {
      continue;
    }
    std::filesystem::remove(out / file, error);
    if (error) {
      return core::fail(
          std::format("cannot remove {}: {}", (out / file).string(), error.message()));
    }
    ++removed;
    for (auto folder = (out / file).parent_path();
         folder != out && std::filesystem::is_empty(folder, error); folder = folder.parent_path()) {
      std::filesystem::remove(folder, error);
    }
  }
  return removed;
}

} // namespace dwe::dwx::cooking
