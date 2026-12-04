#include "EssentialContent.hpp"

#include <dwe/assets/digimon_table.hpp>
#include <dwe/core/yaml.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <map>
#include <set>
#include <string_view>
#include <utility>

namespace dwe::app {
namespace {

constexpr std::array<std::string_view, 3> BaseFolders{"rules/", "map/", "story/"};

using Found = std::map<std::string, std::string, std::less<>>;

struct Scan {
  const std::set<std::string, std::less<>>* species;
  std::string_view file;
  Found* found;

  void name(std::string_view text) const {
    if (species->contains(text) && !found->contains(text)) {
      found->emplace(std::string{text}, std::string{file});
    }
  }
};

void scanYaml(const core::YamlNode& node, const Scan& scan) {
  if (node.isScalar()) {
    scan.name(node.text());
    return;
  }
  if (node.isSequence()) {
    for (const core::YamlNode& item : node.items()) {
      scanYaml(item, scan);
    }
    return;
  }
  if (node.isMapping()) {
    for (const core::YamlEntry& entry : node.entries()) {
      scanYaml(entry.value, scan);
    }
  }
}

// Every double- or single-quoted string of a Lua script.
void scanLua(std::string_view text, const Scan& scan) {
  std::size_t at = 0;
  while ((at = text.find_first_of("\"'", at)) != std::string_view::npos) {
    const char quote = text[at];
    const std::size_t end = text.find(quote, at + 1);
    if (end == std::string_view::npos) {
      return;
    }
    scan.name(text.substr(at + 1, end - at - 1));
    at = end + 1;
  }
}

void scanSource(const assets::VirtualFileSystem& files, const assets::AssetSource& source,
                const Scan& scan) {
  auto bytes = files.read(source);
  if (!bytes) {
    return;
  }
  const std::string_view text{reinterpret_cast<const char*>(bytes->data()), bytes->size()};
  const std::string extension = source.file.extension().string();
  if (extension == ".lua") {
    scanLua(text, scan);
  } else if (extension == ".yaml") {
    if (auto root = core::parseYaml(text)) {
      scanYaml(*root, scan);
    }
  }
}

bool inBaseFolder(std::string_view id) {
  return std::ranges::any_of(BaseFolders,
                             [id](std::string_view folder) { return id.starts_with(folder); });
}

std::set<std::string, std::less<>> speciesIds(const assets::VirtualFileSystem& files) {
  std::set<std::string, std::less<>> ids;
  if (auto table = assets::loadDigimonTable(files, *assets::AssetId::parse("data/digimon"))) {
    for (const assets::DigimonRow& row : table->digimon) {
      ids.insert(row.id);
    }
  }
  return ids;
}

} // namespace

std::vector<EssentialSpecies> essentialSpecies(const assets::VirtualFileSystem& files) {
  const auto species = speciesIds(files);
  Found found;
  for (const assets::AssetId& id : files.ids()) {
    if (!inBaseFolder(id.str())) {
      continue;
    }
    for (const assets::AssetSource& source : files.sources(id)) {
      if (files.packOf(source).origin == assets::PackOrigin::Engine) {
        scanSource(files, source, {.species = &species, .file = id.str(), .found = &found});
      }
    }
  }
  std::vector<EssentialSpecies> essentials;
  for (auto& [name, file] : found) {
    essentials.push_back({.species = name, .namedBy = std::move(file)});
  }
  return essentials;
}

} // namespace dwe::app
