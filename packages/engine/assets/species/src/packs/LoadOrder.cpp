#include "packs/LoadOrder.hpp"

#include <SpeciesPacks.hpp>
#include <dwe/assets/yaml_reader.hpp>
#include <dwe/core/yaml.hpp>

#include <algorithm>
#include <format>
#include <fstream>
#include <sstream>

namespace dwe::species {

namespace {

std::vector<std::string> everyFolder(const std::filesystem::path& folder) {
  std::vector<std::string> ids;
  std::error_code error;
  for (const auto& entry : std::filesystem::directory_iterator{folder, error}) {
    const std::string name = entry.path().filename().string();
    if (entry.is_directory(error) && !entry.is_symlink(error) &&
        name.find(SpeciesIdSeparator) != std::string::npos && !name.starts_with('.')) {
      ids.push_back(name);
    }
  }
  std::ranges::sort(ids);
  return ids;
}

} // namespace

core::Result<std::vector<std::string>> readLoadOrder(const std::filesystem::path& folder) {
  const std::filesystem::path file = folder / SpeciesLoadOrderFile;
  std::ifstream stream{file, std::ios::binary};
  if (!stream) {
    return everyFolder(folder);
  }
  std::ostringstream text;
  text << stream.rdbuf();
  auto root = core::parseYaml(text.str());
  if (!root) {
    return core::fail(std::format("{}: {}", file.string(), root.error().message));
  }
  assets::YamlReader reader;
  std::vector<std::string> ids;
  if (reader.expectKeys(*root, "load order", {"format", "enabled"})) {
    for (const core::YamlNode& item : reader.sequence(reader.field(*root, "enabled"), "enabled")) {
      ids.push_back(reader.text(item));
    }
  }
  return reader.finish(std::move(ids), file.string());
}

} // namespace dwe::species
